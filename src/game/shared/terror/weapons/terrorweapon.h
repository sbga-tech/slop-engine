// TerrorWeapon.h
// Base weapon functionality for Terror
// Author: Matthew D. Campbell, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef TERROR_WEAPON_H
#define TERROR_WEAPON_H

#ifdef _WIN32
#pragma once
#endif

#include "weapon_csbase.h"
#include "util_shared.h"
#include "utlmap.h"

#if defined( CLIENT_DLL )
	#define CTerrorWeapon C_TerrorWeapon
	#include "clientterrorplayer.h"
#else
	struct animevent_t;
	#include "terrorplayer.h"
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * Terror-specific weapon info parsed from weapon_*.txt
 */
class CTerrorWeaponInfo : public CCSWeaponInfo
{
public:
	DECLARE_CLASS_GAMEROOT( CTerrorWeaponInfo, CCSWeaponInfo );

	CTerrorWeaponInfo();
	virtual ~CTerrorWeaponInfo();

	static CTerrorWeaponInfo *GetWeaponInfo( CSWeaponID weaponID );

	virtual void Parse( ::KeyValues *pKeyValuesData, const char *szWeaponName );
	void Reload( void );
	virtual void Precache( void ) const;

	float GetVerticalPunch( void ) const;
	float GetHorizontalPunch( void ) const;
	float GetHorizontalPunchDirChance( void ) const;
	float GetSpreadPerShot( void ) const;
	float GetMaxSpread( void ) const;
	float GetSpreadDecay( void ) const;
	float GetMinDuckingSpread( void ) const;
	float GetMinStandingSpread( void ) const;
	float GetMinInAirSpread( void ) const;
	float GetMaxMovementSpread( void ) const;
	const QAngle &GetPelletScatter( void ) const;
	float GetPelletScatterYaw( void ) const;
	float GetReloadDuration( void ) const;
	float GetDualReloadDuration( void ) const;
	float GetDeployDuration( void ) const;
	float GetDualDeployDuration( void ) const;
	const char * GetViewModelName( const char *character, bool dualWielding ) const;
	const char * GetViewModelAddonName( const char *character, bool dualWielding ) const;
	const char *GetDualPlayerModel( void ) const;
	const char *GetAddonAttachmentName( void ) const;
	const char *GetWorldModel( void ) const;

	int GetPenetrationNumLayers( void ) const;
	float GetPenetrationPower( void ) const;
	float GetPenetrationMaxDistance( void ) const;
	float GetCharacterPenetrationMaxDistance( void ) const;
	float GetGainRange( void ) const;

	float GetMaxAutoAimDeflection( void ) const;
	float GetMaxAutoAimRange( void ) const;
	float WeaponAutoAimScale( void ) const;

	int GetLoadoutSlots( void ) const;

	Vector GetAddonOffset( void ) const;
	QAngle GetAddonAngles( void ) const;

private:
	int m_loadoutSlots;
	float m_maxAutoAimDeflection1;
	float m_maxAutoAimRange1;
	float m_weaponAutoAimScale;
	float m_verticalPunch;
	float m_horizontalPunch;
	float m_horizontalPunchDirChance;
	float m_spreadPerShot;
	float m_maxSpread;
	float m_spreadDecay;
	float m_minDuckingSpread;
	float m_minStandingSpread;
	float m_minInAirSpread;
	float m_maxMovementSpread;
	QAngle m_pelletScatter;
	float m_reloadDuration;
	float m_dualReloadDuration;
	float m_deployDuration;
	float m_dualDeployDuration;

	int m_penetrationNumLayers;
	float m_penetrationPower;
	float m_penetrationMaxDistance;
	float m_characterPenetrationMaxDistance;
	float m_flGainRange;

	typedef CUtlMap< const char *, const char * > ViewmodelMap;
	ViewmodelMap m_viewmodelAddons;

	char m_dualViewModel[ MAX_WEAPON_STRING ];
	char m_dualPlayerModel[ MAX_WEAPON_STRING ];
	char m_addonAttachmentName[ MAX_WEAPON_STRING ];

	Vector m_vecAddonOffset;
	QAngle m_vecAddonAngles;

	char m_worldModel[ MAX_WEAPON_STRING ];

	void RemoveViewmodels( void );
};


//-----------------------------------------------------------------------------------------------------------
/**
 * The base Terror weapon
 */
class CTerrorWeapon : public CWeaponCSBase, public IResponseRulesWeaponSource
{
public:
	DECLARE_CLASS( CTerrorWeapon, CWeaponCSBase );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();
#endif

	CTerrorWeapon();

	CTerrorWeaponInfo const	&GetTerrorWeaponData( void ) const;
	virtual const char *GetViewModel( int viewmodelindex = 0 ) const;

#ifdef CLIENT_DLL
	virtual CStudioHdr *OnNewModel( void );
	virtual bool		ComputeStencilState( ShaderStencilState_t *pStencilState );
#endif

#ifdef GAME_DLL
	virtual bool ShouldPrecache( void );
#endif 

	virtual void Precache( void );
	virtual void Spawn( void );
	virtual void ItemPostFrame( void );					// called each frame by the player PostThink
	virtual bool IsAttacking( void ) const;
	bool IsInMeleeAttack( void ) const { return m_inSwing; }
	virtual bool IsDualWielding( void ) const;
#ifdef GAME_DLL
	virtual bool CanPlayerTouch( CCSPlayer *player );
	virtual void DefaultTouch( CBaseEntity *pOther );	// default weapon touch
	virtual void Drop( const Vector &vecVelocity );
#else
	virtual bool CanPlayerTouch( C_CSPlayer *player ) { return false; }
#endif

	int GetLoadoutSlots( void ) const
	{
		if ( IsDualWielding() )
			return GetTerrorWeaponData().GetLoadoutSlots() * 2;

		return GetTerrorWeaponData().GetLoadoutSlots();
	}

#ifdef GAME_DLL
	// Sets us up so players other than the dropping player can catch this weapon for a few seconds
	void OnDropped( CTerrorPlayer *droppingPlayer, CTerrorPlayer *targetPlayer );
	virtual CBaseCombatCharacter *GetDroppingPlayer( void ) const;
	virtual CBaseCombatCharacter *GetDropTarget( void ) const;

	void SetPickedUpOnTransition( void ) { m_bPickedUpOnTransition = true; }

	void ScriptSetClip1( int clip ) { m_iClip1 = clip; }
	void ScriptSetClip2( int clip ) { m_iClip2 = clip; }
#endif

	CTerrorPlayer* GetPlayerOwner( void ) const;
	virtual bool CanPlayerMove( void ) const;

	virtual bool HasSecondaryMelee( void ) { return true; }
	virtual bool CanSecondaryMeleeInterruptReload( void ) { return true; }
	virtual void ItemBusyFrame( void );
	virtual void SecondaryAttack( void );
	virtual bool Deploy( void );
	virtual float GetReloadDurationModifier( void );
	virtual float GetDeployDurationModifier( void );
	virtual bool CanDeploy( void );
	virtual bool CanDeployFor( CTerrorPlayer *pPlayer );
	virtual bool CanFidget( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual bool IsDroppedWhenHolstered( void ) const { return false; }
	void SetHolsterForcedBy( CBaseEntity* pAttacker ) { m_holsterForcedBy = pAttacker; }

	virtual bool WantsCSItemPostFrame( void ) const;
	virtual bool UseAction( void ) { return false; }

	virtual void OnStunned( float duration );
	virtual void OnPouncedUpon( void );
	virtual void OnOwnerTakeDamage( const CTakeDamageInfo &info ){}

	bool HasBeenPreviouslyHit( CBaseEntity *entity ) const;			// return true if the given entity has already been hit during this attack
	bool DidHitSomething( void ) const;					// return true if we have registered any hits
	void MarkAsHit( CBaseEntity *entity );
	void ResetHits( void );								// forget all previously marked hits

	virtual bool AddUpgrade( SurvivorUpgradeType upgrade ) { return false; }
	virtual void RemoveUpgrade( SurvivorUpgradeType upgrade ) {}
	virtual void RemoveAllUpgrades( void ) {}
	virtual bool HasUpgrade( SurvivorUpgradeType upgrade ) const { return false; }

#ifdef CLIENT_DLL 
	virtual bool Simulate( void );
	virtual void OverrideMouseInput( float *x, float *y );
	virtual bool ShouldDrawPickup( void );
#endif

#ifdef GAME_DLL
	virtual void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
#endif

	virtual Activity WeaponTranslateMainActivity( Activity actDesired );

	//-----------------------------------------------------------------------------
	virtual Activity CalcViewmodelLayerActivity( Activity vmActivity ) const;
	virtual Activity TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity GetViewmodelMeleeActivity( void ) const;
	virtual int		 GetLayerForViewmodelActivity( Activity vmActivity ) const;

	inline Activity GetDeployActivity( void );

	// IResponseRulesWeaponSource
	virtual const char *GetResponseRulesWeaponName( void ) const;

	virtual bool IsHelpingHandExtended( void ) const;
	void SuppressHelpingHands( float duration = 0.0f );
	bool HelpingHandPrimaryAttack( void );			// Returns true if Helping Hands turns the attack into a revive
	bool HelpingHandSecondaryAttack( void );		// Returns true if Helping Hands turns the attack into a drag
	enum HelpingHandState
	{
		HELPING_HAND_INACTIVE,
		HELPING_HAND_WAITING_TO_EXTEND,
		HELPING_HAND_EXTENDING,
		HELPING_HAND_LOOPING,
		HELPING_HAND_EXTENDING_TO_INCAP,
		HELPING_HAND_LOOPING_TO_INCAP,
		HELPING_HAND_RETRACT,
		HELPING_HAND_RETRACT_FROM_INCAP,
	};

	void BloodyWeapon_Increment( void );
	float GetBloodyWeaponPercent( void ) const;

public:
// FTYPEDESC_INSENDTABLE STUFF
	CNetworkVarEmbedded( IntervalTimer, m_helpingHandTimer );

	CNetworkVar( HelpingHandState, m_helpingHandState );
	CNetworkHandle( CBaseEntity, m_helpingHandTarget );
	CNetworkVar( float, m_helpingHandExtendDuration );
	bool m_bPlayingHelpingHandAnim;

protected:
	CNetworkVar( float, m_reloadQueuedStartTime );			// If we try to reload while shooting, reload when possible until the timer is elapsed
	CNetworkVar( bool, m_releasedAltFireButton );

private:
	CNetworkVar( bool, m_releasedFireButton );
	CNetworkVar( bool, m_isHoldingFireButton );		// true when we've shot at least one bullet and are still holding down the fire button
	CNetworkVar( bool, m_isHoldingAltFireButton );		// true when we've shot at least one bullet and are still holding down the fire button

	CNetworkVar( int, m_iBloodyWeaponLevel );		// similar to bloody hands, but preserved in the weapon so survivors can pick up a bloody axe

// FTYPEDESC_INSENDTABLE STUFF (end)

	CNetworkVar( bool, m_bPickedUpOnTransition );
public:
	CNetworkVarEmbedded( CountdownTimer, m_helpingHandSuppressionTimer );
	CNetworkVarEmbedded( IntervalTimer, m_helpingHandTargetTimer );	// time since we moused over a valid target
	virtual bool CanExtendHelpingHand( void ) const;
	void SetHelpingHandState( HelpingHandState handState );
	virtual bool Reload( void );
	bool IsPlayingHelpingHandAnim( void );
	void SetPlayingHelpingHandAnim( bool bState );
	void HelpingHandSendWeaponAnim( int iActivity );
	virtual bool SendWeaponAnim( int iActivity );

#ifdef CLIENT_DLL
	int GetFlashlightAttachment( void ) const { return m_flashlightAttachment; }
#endif

	bool WasDroppedByInfected( void ) { return ( m_DroppedByInfectedGender != GENDER_NONE ); }
	int GetDroppedByInfectedGender( void ) { return m_DroppedByInfectedGender; }
	void SetDroppedByInfected( bool bState, int gender = GENDER_NONE ) { m_DroppedByInfectedGender = ( bState ) ? gender : GENDER_NONE; }

protected:
	virtual Vector GetSwingForward( void );	// The center of our swing.  For most weapons, this is just our EyeForward
	virtual void TrySwing( float attackInterval, float swingDuration, float range );	// try to start a swing in PrimaryAttack/SecondaryAttack.  returns true if a swing starts.
	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime ) ;	// deals damage and plays hit effects.  returns true if this hit stops the swing.
	virtual void OnSwingStart( void );
	virtual void OnSwingEnd( bool hitAnything );
	virtual void DoSwing( void );

	// Primary Fire
	void PreventFireUntilButtonReleased( void ) { m_releasedFireButton = false; }
	bool IsFirePreventedUntilButtonRelease( void ) const { return !m_releasedFireButton; }
	void MarkAsHoldingFireButton( void ) { m_isHoldingFireButton = true; }
	bool IsHoldingFireButton( void ) const { return m_isHoldingFireButton; }

	// Secondary Fire
	void PreventAltFireUntilButtonReleased( void ) { m_releasedAltFireButton = false; }
	bool IsAltFirePreventedUntilButtonRelease( void ) const { return !m_releasedAltFireButton; }
	void MarkAsHoldingAltFireButton( void ) { m_isHoldingAltFireButton = true; }
	bool IsHoldingAltFireButton( void ) const { return m_isHoldingAltFireButton; }

	void StartAttackTimer( float duration );	// allow derived classes to adjust our attack timer
	const CountdownTimer& GetAttackTimer( void ) const;
	void SetSwingRange( float range ){ m_swingRange = range;}
	void StartSwingTimer( float duration );	// allow derived classes to adjust our swing timer
	const CountdownTimer& GetSwingTimer( void ) const;
	void SetLastSwingVector(Vector swing){m_lastSwingVector = swing;}
	void SetInSwing(bool setting){m_inSwing = setting;}
	void SetStruckCount(int count){m_struckCount = count;}
	int GetStruckCount( void ) { return m_struckCount; }
	void SetSwingTries(int tries){m_numSwingTries = tries;}

	virtual float SwingYawStart( void ) const;
	virtual float SwingYawEnd( void ) const;
	virtual float SwingPitchStart( void ) const { return 0.0f; }
	virtual float SwingPitchEnd( void ) const { return 0.0f; }

	//--------------------------------------------------------------------------------------------------------------
	/**
	 * Iterate over all entities struck, invoking functor on each.
	 * If functor returns false, stop iteration and return false.
	 */
	template < typename Functor >
	bool ForEachStruck( Functor &func )
	{
		for ( int i=0; i<m_struckCount; ++i )
		{
			if ( !m_struck[i] )
				continue;

			if ( !func( m_struck[i] ) )
				return false;
		}

		return true;
	}

	virtual void CheckQueuedReload( void );
	virtual void CheckCancelledReload( void );
	CNetworkVar( float,	m_flReloadCancelTime );

private:
	CTerrorWeapon( const CTerrorWeapon & ) {}

	void UpdateHelpingHand( void );
	CBaseEntity *DetermineHelpTarget( );

	/**
	 * Melee 'swing' attacks - this can be used for bullets in the future, as well.
	 */
	// Changed this status from private to protected for melee weapons (sjb)
protected:
	CNetworkVarEmbedded( CountdownTimer, m_attackTimer );	// must be elapsed before we can attack again
	CNetworkVarEmbedded( CountdownTimer, m_swingTimer );	// time left in the swing	

	Vector m_lastSwingVector;							// last tick's arm vector

private:
	bool m_inSwing;
	float m_swingRange;
	int m_initialSwingTargets;

// Changed this status from private to protected for melee weapons (sjb)
protected:
	bool TestSwingCollision( const Vector &swingVector );	// do collision with players and objects
	EHANDLE m_holsterForcedBy;

public:
	void SetUpgradedPrimaryAmmoCount( int nCount )	{ m_nUpgradedPrimaryAmmoLoaded = nCount; }
	int GetUpgradedPrimaryAmmoCount()				{ return m_nUpgradedPrimaryAmmoLoaded; }

private:
	enum { MAX_STRUCK = 128 };
	EHANDLE m_struck[ MAX_STRUCK ];						// keep track of objects struck during a swing
	int m_struckCount;
	int m_numSwingTries;

	CNetworkVar( unsigned char, m_nUpgradedPrimaryAmmoLoaded );	// Of all the bullets in my clip, how many are upgraded?

#ifdef GAME_DLL
	bool m_isStomp;
	EHANDLE m_stompTarget;

	CHandle<CTerrorPlayer> m_droppingPlayer;
	CHandle<CTerrorPlayer> m_dropTargetPlayer;
	CountdownTimer m_dropTimer;
	void GiveThink( void );
	CountdownTimer m_upgradeWarnTimer;					// throttle how often we emit HintMessage warnings to use upgrades 
#endif

	CNetworkVar( int, m_DroppedByInfectedGender );

	CountdownTimer m_dizzyDirectionTimer;	// While incap, how often we change our dizzy direction
	float m_dizzyX;
	float m_dizzyY;

	CountdownTimer m_impactSoundInterval;

#ifdef CLIENT_DLL
	int m_flashlightAttachment;
#endif
};


//--------------------------------------------------------------------------------------------------------
inline void CTerrorWeapon::ResetHits( void )
{
	m_struckCount = 0;
}

inline bool CTerrorWeapon::DidHitSomething( void ) const
{
	return ( m_struckCount > 0 );
}

inline bool CTerrorWeapon::WantsCSItemPostFrame( void ) const
{
	return true;
}

inline bool CTerrorWeapon::IsDualWielding( void ) const
{
	return false;
}

inline bool CTerrorWeapon::CanPlayerMove( void ) const
{
	return true;
}

inline Activity CTerrorWeapon::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY;
}

inline float CTerrorWeaponInfo::GetVerticalPunch( void ) const
{
	return m_verticalPunch;
}

inline float CTerrorWeaponInfo::GetHorizontalPunch( void ) const
{
	return m_horizontalPunch;
}

inline float CTerrorWeaponInfo::GetHorizontalPunchDirChance( void ) const
{
	return m_horizontalPunchDirChance;
}

inline float CTerrorWeaponInfo::GetSpreadPerShot( void ) const
{
	return m_spreadPerShot;
}

inline float CTerrorWeaponInfo::GetMaxSpread( void ) const
{
	return m_maxSpread;
}

inline float CTerrorWeaponInfo::GetSpreadDecay( void ) const
{
	return m_spreadDecay;
}

inline float CTerrorWeaponInfo::GetMinDuckingSpread( void ) const
{
	return m_minDuckingSpread;
}

inline float CTerrorWeaponInfo::GetMinStandingSpread( void ) const
{
	return m_minStandingSpread;
}

inline float CTerrorWeaponInfo::GetMinInAirSpread( void ) const
{
	return m_minInAirSpread;
}

inline float CTerrorWeaponInfo::GetMaxMovementSpread( void ) const
{
	return m_maxMovementSpread;
}

inline const QAngle &CTerrorWeaponInfo::GetPelletScatter( void ) const
{
	return m_pelletScatter;
}

inline float CTerrorWeaponInfo::GetReloadDuration( void ) const
{
	return m_reloadDuration;
}

inline float CTerrorWeaponInfo::GetDeployDuration( void ) const
{
	return m_deployDuration;
}

inline float CTerrorWeaponInfo::GetDualReloadDuration( void ) const
{
	return m_dualReloadDuration;
}

inline float CTerrorWeaponInfo::GetDualDeployDuration( void ) const
{
	return m_dualDeployDuration;
}

inline float CTerrorWeaponInfo::GetMaxAutoAimDeflection( void ) const
{
	return ( float ) cos( DEG2RAD( m_maxAutoAimDeflection1 ) );
}

inline float CTerrorWeaponInfo::GetMaxAutoAimRange( void ) const
{
	return m_maxAutoAimRange1;
}

inline float CTerrorWeaponInfo::WeaponAutoAimScale( void ) const
{
	return m_weaponAutoAimScale;
}

inline int CTerrorWeaponInfo::GetLoadoutSlots( void ) const
{
	return m_loadoutSlots;
}

inline const char *CTerrorWeaponInfo::GetDualPlayerModel( void ) const
{
	return m_dualPlayerModel;
}

inline const char *CTerrorWeaponInfo::GetAddonAttachmentName( void ) const
{
	return m_addonAttachmentName;
}

inline int CTerrorWeaponInfo::GetPenetrationNumLayers( void ) const
{
	return m_penetrationNumLayers;
}

inline float CTerrorWeaponInfo::GetPenetrationPower( void ) const
{
	return m_penetrationPower;
}

inline float CTerrorWeaponInfo::GetPenetrationMaxDistance( void ) const
{
	return m_penetrationMaxDistance;
}

inline float CTerrorWeaponInfo::GetCharacterPenetrationMaxDistance( void ) const
{
	return m_characterPenetrationMaxDistance;
}

inline float CTerrorWeaponInfo::GetGainRange( void ) const
{
	return m_flGainRange;
}

inline CTerrorWeapon *ToTerrorWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( !pWeapon )
		return NULL;
	return assert_cast<CTerrorWeapon *>(pWeapon);
}

inline CTerrorWeapon *ToTerrorWeapon( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return NULL;
	CBaseCombatWeapon *pWeapon = pEntity->MyCombatWeaponPointer();
	return assert_cast<CTerrorWeapon *>(pWeapon);
}

//--------------------------------------------------------------------------------------------------------
extern CBaseEntity::UseType GetUseTypeForWeapon( CBaseEntity *pActivator, CSWeaponID weaponID, int ammoInWeapon, int extraAmmo, CSWeaponID *weaponIDToDrop, bool bUpgraded );

//--------------------------------------------------------------------------------------------------------
// Melee ConVars used by most weapons
extern ConVar ZombieGunSwingInterval;
extern ConVar ZombieGunSwingDuration;
extern ConVar ZombieGunRange;
extern ConVar ZombieGunDamage;
extern ConVar ZombieGunForce;
extern ConVar ZombieGunStunDuration;


#endif // TERROR_WEAPON_H
