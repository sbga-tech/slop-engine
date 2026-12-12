// TerrorPlayer.h
// Player class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
#include "zoneswitches.h"
#include "terrorplayer.h"
#include "zombiemanager.h"
#include "vocalizer.h"
#include "functorutils.h"
#include "terrorfunctorutils.h"
#include "zombiecolors.h"
#include "bone_setup.h"
#include "pickupcontroller.h"
#include "weapons/painpills.h"
#include "checkpoint.h"
#include "terror.h"
#include "hierarchy.h"
#include "entityflame.h"
#include "fmtstr.h"
#include "engine/ienginesound.h"
#include "cs_gamerules.h"
#include "terrorammodef.h"
#include "client.h"
#include "team.h"
#include "basecsgrenade_projectile.h"
#include "weapons/terrorweapon.h"
#include "hintmessage.h"
#include "ai_criteria.h"
#include "abilities/baseability.h"
#include "awardpool.h"
#include "weapons/terrorgun.h"
#include "effects/explosion.h"
#include "transitioningplayer.h"
#include "utlmap.h"
#include "datacache/imdlcache.h"
#include "npcevent.h"
#include "eventlist.h"
#include "zombiebot/witch/witch.h"
#include "vphysics/player_controller.h"
#include "playerreport.h"
#include "nextbotmanager.h"
#include "nextbotbodyinterface.h"
#include "music.h"
#include "eventlog.h"
#include "terroractivities.h"
#include "particle_parse.h"
#include "tutor.h"
#include "escaperoute.h"
#include "abilities/tongue.h"
#include "abilities/charge.h"
#include "terrorgamerules.h"
#include "weapons/firstaidkit.h"
#include "weapons/chainsaw.h"
#include "fogvolume.h"
#include "abilities/vomit.h"
#include "abilities/leap.h"
#include "weapons/mountedgunserver.h"
#include "weapons/mountedweaponserver.h"
#include "playerspawn.h"
#include "env_tonemap_controller.h"
#include "effects/inferno.h"
#include "te_effect_dispatch.h"
#include "basepropdoor.h"
#include "doors.h"
#include "terrorpanels.h"
#include "survivorbot/survivorbot.h"
#include "zombieplayerbot/tank/tank.h"
#include "zombieplayerbot/boomer/boomer.h"
#include "zombieplayerbot/smoker/smoker.h"
#include "zombieplayerbot/hunter/hunter.h"
#include "zombieplayerbot/charger/charger.h"
#include "zombieplayerbot/spitter/spitter.h"
#include "zombieplayerbot/jockey/jockey.h"
#include "ai_basenpc.h"	// vecchecktoss
#include "weapons/pipebombprojectile.h"
#include "bot_util.h"
#include "shared_util.h"
#include "itemweaponspawn.h"
#include "tier0/icommandline.h"
#include "weapon_basecsgrenade.h"
#include "cvisibilitymonitor.h"
#include "survivorposition.h"
#include "playercollector.h"
#include "l4d_gamestats.h"
#include "rumble_shared.h"
#include "ai_speechqueue.h"
#include "weapons/firstaidkit.h"
#include "func_elevator.h"
#include "trains.h"
#include "world.h"
#include "ixboxsystem.h"
#include "terrorplayerresource.h"
#include "terrorshared.h"
#include "weapons/meleeweaponinfo.h"
#include "weapons/terrormeleeweapon.h"
#include "director_session.h"
#include "director_scriptedevents.h"
#include "director_versus.h"
#include "director_challenge.h"
#include "director_survival.h"
#include "upgradeitems.h"
#include "cdll_int.h"
#include "holiday_gift.h"
#include "pointscriptusetarget.h"
#include "nav_mesh.h"



// memdbgon must be the last include file in a .cpp file!!!
#ifdef GAME_DLL
#include "entitypoints.h"
#endif
#include "tier0/memdbgon.h"

extern ConVar BoomerLeakerChance;	// For leaker variant
extern ConVar z_charger_pound_dmg;	// For charger's pound anim event
extern ConVar ZombiePopulation;

// Whether or not the female boomer is allowed to spawn
ConVar z_female_boomer_spawn_chance( "z_female_boomer_spawn_chance", "25", FCVAR_CHEAT | FCVAR_GAMEDLL );
extern ConVar ZombieWitchAlwaysKills;

static gender_t g_ZombieReplacementGender = GENDER_NONE;

ConVar z_holiday_gift_drop_chance( "z_holiday_gift_drop_chance", "0.3", FCVAR_CHEAT | FCVAR_GAMEDLL, "", true, 0.0, true, 1.0 );
static CountdownTimer s_GiftDropTimer;
static int s_LastServerCount = -1;

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( player, CTerrorPlayer );
PRECACHE_REGISTER(player);

//--------------------------------------------------------------------------------------------------------
BEGIN_SEND_TABLE_NOBASE( CTerrorPlayer, DT_TerrorLocalPlayerExclusive )
	SendPropVector( SENDINFO(m_shoveForce), -1,  SPROP_COORD ),
	SendPropBool( SENDINFO( m_airMovementRestricted ) ),
	SendPropDataTable( SENDINFO_DT( m_stunTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropBool( SENDINFO( m_isInMissionStartArea ) ),
	SendPropBool( SENDINFO( m_isCulling ) ),
	SendPropBool( SENDINFO( m_isRelocating ) ),
	SendPropEHandle( SENDINFO( m_pushEntity ) ),
	SendPropFloat( SENDINFO( m_pushDistance ), 0, SPROP_NOSCALE ),
	SendPropInt( SENDINFO( m_ghostSpawnState ) ),
	SendPropInt( SENDINFO( m_ghostSpawnClockMaxDelay ), 10, 0 ),
	SendPropInt( SENDINFO( m_ghostSpawnClockCurrentDelay ), 10, 0 ),
	SendPropTime( SENDINFO( m_flNextShoveTime ) ),
	SendPropInt( SENDINFO( m_iShovePenalty ), 4, SPROP_UNSIGNED ),
	SendPropEHandle( SENDINFO( m_dragTarget ) ),
	SendPropVector( SENDINFO( m_lineOfScrimmagePos ) ),
	SendPropQAngles( SENDINFO( m_lineOfScrimmageAngle ), 10 ),
	SendPropVector( SENDINFO( m_rearLineOfScrimmagePos ) ),
	SendPropQAngles( SENDINFO( m_rearLineOfScrimmageAngle ), 10 ),
	SendPropVector( SENDINFO( m_scrimmageSphereCenter ) ),
	SendPropFloat( SENDINFO( m_scrimmageSphereInitialRadius ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_scrimmageStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_survivorsLineOfScrimmageDistance ), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO( m_isAutoCrouchEnabled ) ),
	SendPropDataTable( SENDINFO_DT( m_autoCrouchTimer ), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropArray(SendPropQAngles(SENDINFO_ARRAY(m_yardLineAngles), 10, 0 ), m_yardLineAngles),
	SendPropArray(SendPropVector(SENDINFO_ARRAY(m_yardLinePos), -1, SPROP_COORD ), m_yardLinePos),
	SendPropDataTable( SENDINFO_DT( m_noAvoidanceTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropInt( SENDINFO(m_nVariantType), Q_log2(NUM_VARIANT_TYPES) - 1, SPROP_UNSIGNED ),
	SendPropTime( SENDINFO( m_TimeForceExternalView ) ),
END_SEND_TABLE()


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST( CTerrorPlayer, DT_TerrorPlayer )
	// Data that only gets sent to the local player.
	SendPropDataTable( "terrorlocaldata", 0, &REFERENCE_SEND_TABLE(DT_TerrorLocalPlayerExclusive), SendProxy_SendLocalDataTable ),

	SendPropFloat( SENDINFO( m_mainSequenceStartTime ), 0, SPROP_NOSCALE ),
	SendPropInt( SENDINFO( m_nSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),

	SendPropInt( SENDINFO( m_grenadeLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_fireLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_flinchLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_fidgetLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_reloadLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_reloadAltLayerSequence ), ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_reloadLayerNumShells ), 5, 0 ),

	SendPropFloat( SENDINFO( m_grenadeLayerStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_fireLayerStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_flinchLayerStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_fidgetLayerStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_reloadLayerStartTime ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_reloadAltLayerStartTime ), 0, SPROP_NOSCALE ),

	SendPropEHandle( SENDINFO( m_hBuildableButtonUseEnt ) ),

	SendPropArray3( SENDINFO_ARRAY3( m_NetGestureSequence ), SendPropInt( SENDINFO_ARRAY( m_NetGestureSequence ), ANIMATION_SEQUENCE_BITS ) ),
	SendPropArray3( SENDINFO_ARRAY3( m_NetGestureActivity ), SendPropInt( SENDINFO_ARRAY( m_NetGestureActivity ), ANIMATION_SEQUENCE_BITS ) ),
	SendPropArray3( SENDINFO_ARRAY3( m_NetGestureStartTime ), SendPropFloat( SENDINFO_ARRAY( m_NetGestureStartTime ) ) ),

	SendPropFloat( SENDINFO( m_fServerAnimStartTime ) ),

	SendPropBool( SENDINFO( m_hasVisibleThreats ) ), 
	SendPropFloat( SENDINFO( m_burnPercent ), 8, 0, 0.0f, 1.0f ),
	SendPropFloat( SENDINFO( m_bbqPercent ), 8, 0, 0.0f, 1.0f ),
	SendPropBool( SENDINFO( m_holdingObject ) ), 
	SendPropFloat( SENDINFO( m_healthBuffer ), 10, 0, 0.0f, 200.0f ),
	SendPropFloat( SENDINFO( m_healthBufferTime ), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO( m_isGoingToDie ) ), 
	SendPropFloat( SENDINFO( m_noiseLevel ), 8, 0, 0.0f, 255.0f ),
	SendPropInt( SENDINFO( m_noiseLevelLatch ), kTerrorNoiseLevelLatchBits, SPROP_UNSIGNED | SPROP_CHANGES_OFTEN ),
	SendPropInt( SENDINFO( m_iBloodyHandsLevel ), 4, SPROP_UNSIGNED ),
	SendPropDataTable( SENDINFO_DT( m_itTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropBool( SENDINFO( m_bAdrenalineActive ) ),
	SendPropInt( SENDINFO( m_survivorCharacter ), 8, 0 ),
	SendPropInt( SENDINFO( m_zombieClass ), 8, 0 ),
	SendPropInt( SENDINFO( m_zombieState ), 8, 0 ),
	SendPropBool( SENDINFO( m_isIncapacitated ) ),
	SendPropBool( SENDINFO( m_isCalm ) ),
	SendPropEHandle( SENDINFO( m_useActionOwner ) ),
	SendPropEHandle( SENDINFO( m_useActionTarget ) ),
	SendPropInt( SENDINFO( m_iCurrentUseAction ), Q_log2(NUM_USE_ACTIONS)+1, SPROP_UNSIGNED ),
	SendPropEHandle( SENDINFO( m_reviveOwner ) ),
	SendPropEHandle( SENDINFO( m_reviveTarget ) ),
	SendPropEHandle( SENDINFO( m_tongueVictim ) ),
	SendPropEHandle( SENDINFO( m_tongueOwner ) ),
	SendPropDataTable( SENDINFO_DT( m_tongueVictimTimer ), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropVector( SENDINFO(m_initialTonguePullDir), -1,  SPROP_COORD ),
	SendPropBool( SENDINFO( m_isHangingFromTongue ) ),
	SendPropBool( SENDINFO( m_reachedTongueOwner ) ),
	SendPropBool( SENDINFO( m_isProneTongueDrag ) ),
	SendPropEHandle( SENDINFO( m_positionEntity ) ),
	SendPropEHandle( SENDINFO( m_customAbility ) ),
	SendPropArray( SendPropInt( SENDINFO_ARRAY(m_checkpointAwardCounts), 8, 0 ), m_checkpointAwardCounts ),
	SendPropArray( SendPropInt( SENDINFO_ARRAY(m_missionAwardCounts), 8, 0 ), m_missionAwardCounts ),
	SendPropArray( SendPropInt( SENDINFO_ARRAY(m_checkpointZombieKills), 16, 0 ), m_checkpointZombieKills ),
	SendPropArray( SendPropInt( SENDINFO_ARRAY(m_missionZombieKills), 16, 0 ), m_missionZombieKills ),
	SendPropInt( SENDINFO( m_checkpointSurvivorDamage ), 16, 0 ),
	SendPropInt( SENDINFO( m_missionSurvivorDamage ), 16, 0 ),
	SendPropArray( SendPropInt( SENDINFO_ARRAY(m_classSpawnCount), 16, 0 ), m_classSpawnCount ),
	SendPropInt (SENDINFO(m_iMaxHealth), 16, 0 ),

	SendPropFloat( SENDINFO( m_maxDeadDuration ), 0, SPROP_NOSCALE ),
	SendPropFloat( SENDINFO( m_totalDeadDuration ), 0, SPROP_NOSCALE ),

	SendPropFloat( SENDINFO( m_jumpSupressedUntil ) ),

	SendPropInt( SENDINFO( m_checkpointMedkitsUsed ) ),
	SendPropInt( SENDINFO( m_checkpointPillsUsed ) ),
	SendPropInt( SENDINFO( m_missionMedkitsUsed ) ),
	SendPropInt( SENDINFO( m_missionPillsUsed ) ),
	SendPropInt( SENDINFO( m_checkpointMolotovsUsed ) ),
	SendPropInt( SENDINFO( m_missionMolotovsUsed ) ),
	SendPropInt( SENDINFO( m_checkpointPipebombsUsed ) ),
	SendPropInt( SENDINFO( m_missionPipebombsUsed ) ),
	SendPropInt( SENDINFO( m_checkpointBoomerBilesUsed ) ),
	SendPropInt( SENDINFO( m_missionBoomerBilesUsed ) ),
	SendPropInt( SENDINFO( m_checkpointAdrenalinesUsed ) ),
	SendPropInt( SENDINFO( m_missionAdrenalinesUsed ) ),
	SendPropInt( SENDINFO( m_checkpointDefibrillatorsUsed ) ),
	SendPropInt( SENDINFO( m_missionDefibrillatorsUsed ) ),
	SendPropInt( SENDINFO( m_checkpointDamageTaken ) ),
	SendPropInt( SENDINFO( m_missionDamageTaken ) ),
	SendPropInt( SENDINFO( m_checkpointReviveOtherCount ) ),
	SendPropInt( SENDINFO( m_missionReviveOtherCount ) ),
	SendPropInt( SENDINFO( m_checkpointFirstAidShared ) ),
	SendPropInt( SENDINFO( m_missionFirstAidShared ) ),
	SendPropInt( SENDINFO( m_checkpointIncaps ) ),	
	SendPropInt( SENDINFO( m_missionIncaps ) ),	
	SendPropInt( SENDINFO( m_checkpointDamageToTank ) ),
	SendPropInt( SENDINFO( m_checkpointDamageToWitch ) ),
	SendPropInt( SENDINFO( m_missionAccuracy ) ),
	SendPropInt( SENDINFO( m_checkpointHeadshots ) ),
	SendPropInt( SENDINFO( m_checkpointHeadshotAccuracy ) ),
	SendPropInt( SENDINFO( m_missionHeadshotAccuracy ) ),
	SendPropInt( SENDINFO( m_checkpointDeaths ) ),
	SendPropInt( SENDINFO( m_missionDeaths ) ),
	SendPropInt( SENDINFO( m_checkpointMeleeKills ) ),
	SendPropInt( SENDINFO( m_missionMeleeKills ) ),	

	SendPropInt( SENDINFO( m_checkpointPZIncaps ) ),
	SendPropInt( SENDINFO( m_checkpointPZTankDamage ) ),
	SendPropInt( SENDINFO( m_checkpointPZHunterDamage ) ),
	SendPropInt( SENDINFO( m_checkpointPZSmokerDamage ) ),
	SendPropInt( SENDINFO( m_checkpointPZBoomerDamage ) ),
	SendPropInt( SENDINFO(m_checkpointPZJockeyDamage ) ),
	SendPropInt( SENDINFO(m_checkpointPZSpitterDamage ) ),
	SendPropInt( SENDINFO(m_checkpointPZChargerDamage ) ),
	SendPropInt( SENDINFO( m_checkpointPZKills ) ),
	SendPropInt( SENDINFO( m_checkpointPZPounces ) ),
	SendPropInt( SENDINFO( m_checkpointPZPushes ) ),
	SendPropInt( SENDINFO( m_checkpointPZTankPunches ) ),
	SendPropInt( SENDINFO( m_checkpointPZTankThrows ) ),
	SendPropInt( SENDINFO( m_checkpointPZHung ) ),
	SendPropInt( SENDINFO( m_checkpointPZPulled ) ),
	SendPropInt( SENDINFO( m_checkpointPZBombed ) ),
	SendPropInt( SENDINFO( m_checkpointPZVomited ) ),

	SendPropInt( SENDINFO( m_checkpointPZHighestDmgPounce ), 6, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_checkpointPZLongestSmokerGrab ), 10, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_checkpointPZLongestJockeyRide ), 8, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_checkpointPZNumChargeVictims ), 8, SPROP_UNSIGNED ),

	SendPropBool( SENDINFO( m_isHangingFromLedge ) ),
	SendPropBool( SENDINFO( m_isFallingFromLedge ) ),
	SendPropDataTable( SENDINFO_DT( m_hangTimer ), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropVector( SENDINFO(m_hangAirPos), -1,  SPROP_COORD ),
	SendPropVector( SENDINFO(m_hangPos), -1,  SPROP_COORD ),
	SendPropVector( SENDINFO(m_hangStandPos), -1,  SPROP_COORD ),
	SendPropVector( SENDINFO(m_hangNormal), -1,  SPROP_COORD ),
	SendPropInt( SENDINFO( m_frustration ), 8, 0 ),
	SendPropInt( SENDINFO( m_clientIntensity ), 8, 0 ),	// transmit as 0..100 int

	SendPropEHandle( SENDINFO( m_pummelVictim ) ),
	SendPropEHandle( SENDINFO( m_pummelAttacker ) ),

	SendPropEHandle( SENDINFO( m_carryAttacker ) ),
	SendPropEHandle( SENDINFO( m_carryVictim ) ),

	SendPropEHandle( SENDINFO( m_pounceVictim ) ),
	SendPropEHandle( SENDINFO( m_pounceAttacker ) ),
	SendPropEHandle( SENDINFO( m_jockeyVictim ) ),
	SendPropEHandle( SENDINFO( m_jockeyAttacker ) ),
	SendPropVector( SENDINFO( m_jockeyDesiredMove ) ),
	SendPropBool( SENDINFO( m_jockeyRotatedDesire ) ),

	SendPropInt( SENDINFO( m_knockdownReason ), 2, SPROP_UNSIGNED ),
	SendPropDataTable( SENDINFO_DT( m_knockdownTimer ), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	SendPropDataTable( SENDINFO_DT( m_staggerTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropVector( SENDINFO(m_staggerStart), -1,  SPROP_COORD ),
	SendPropVector( SENDINFO(m_staggerDir), -1,  SPROP_COORD ),
	SendPropFloat( SENDINFO( m_staggerDist ), 0, SPROP_COORD ),
	SendPropDataTable( SENDINFO_DT( m_tugTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropVector( SENDINFO(m_tugStart), -1,  SPROP_COORD ),
	SendPropVector( SENDINFO(m_tugDir), -1,  SPROP_COORD ),
	SendPropFloat( SENDINFO( m_tugDist ), 0, SPROP_COORD ),
	SendPropInt( SENDINFO( m_currentReviveCount ), 8, 0 ),
	SendPropBool( SENDINFO( m_bIsOnThirdStrike ) ),
	SendPropBool( SENDINFO( m_bIsFirstManOut ) ),
	SendPropDataTable( SENDINFO_DT( m_music ), &REFERENCE_SEND_TABLE(DT_Music) ),
	SendPropBool( SENDINFO( m_usingMountedGun ) ), 
	SendPropBool( SENDINFO( m_usingMountedWeapon ) ), 
	SendPropBool( SENDINFO( m_isGhost ) ), 
	SendPropBool( SENDINFO( m_bWasPresentAtSurvivalStart ) ),

	SendPropEHandle( SENDINFO( m_vocalizationSubject ) ),
	SendPropDataTable( SENDINFO_DT( m_vocalizationSubjectTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),

	SendPropVector( SENDINFO( m_pounceStartPosition ), -1,  SPROP_COORD_MP_INTEGRAL ),
	SendPropBool( SENDINFO( m_isAttemptingToPounce ) ),

	SendPropFloat( SENDINFO(m_vomitStart), 0,  SPROP_COORD ),
	SendPropFloat( SENDINFO(m_vomitFadeStart), 0,  SPROP_COORD ),

	SendPropFloat( SENDINFO(m_bashedStart), 0,  SPROP_COORD ),

	SendPropFloat( SENDINFO(m_salivaStart), 0,  SPROP_COORD ),

	SendPropInt( SENDINFO(m_iVersusTeam), 3 ),
	SendPropInt( SENDINFO( m_scrimmageType ) ),

	SendPropEHandle( SENDINFO( m_lookatPlayer ) ),
	SendPropBool( SENDINFO( m_bSurvivorGlowEnabled ) ),
	SendPropBool( SENDINFO( m_bSurvivorPositionHidingWeapons  ) ),
END_SEND_TABLE()

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CTerrorPlayer )
	DEFINE_USEFUNC( OnPlayerUse ),
	DEFINE_INPUTFUNC( FIELD_BOOLEAN, "SetCommentaryStatueMode", InputSetCommentaryStatueMode ),	
	DEFINE_INPUTFUNC( FIELD_FLOAT, "IgnoreFallDamage", InputIgnoreFallDamage ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "IgnoreFallDamageWithoutReset", InputIgnoreFallDamageWithoutReset ),
	DEFINE_INPUTFUNC( FIELD_VOID, "EnableLedgeHang", InputEnableLedgeHang ),
	DEFINE_INPUTFUNC( FIELD_VOID, "DisableLedgeHang", InputDisableLedgeHang ),
	DEFINE_INPUTFUNC( FIELD_STRING,	"SpeakResponseConcept",	InputSpeakResponseConcept ),
	DEFINE_INPUTFUNC( FIELD_STRING, "TeleportToSurvivorPosition", InputTeleportToSurvivorPosition ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ReleaseFromSurvivorPosition", InputReleaseFromSurvivorPosition ),
	DEFINE_INPUTFUNC( FIELD_BOOLEAN, "SetGlowEnabled", InputSetGlowEnabled ),
	DEFINE_INPUTFUNC( FIELD_VOID, "RemoveWeaponUpgrades", InputRemoveWeaponUpgrades ),
	DEFINE_INPUTFUNC( FIELD_VOID, "CancelCurrentScene", InputCancelCurrentScene ),

END_DATADESC()

BEGIN_ENT_SCRIPTDESC( CTerrorPlayer, CBaseCombatCharacter, "Terror Player!" )
	DEFINE_SCRIPTFUNC_NAMED( IsOnASurvivorTeam, "IsSurvivor", "On the survivor team (Otherwise, infected)." )
	DEFINE_SCRIPTFUNC( GetPlayerName, "Get the player's name" )
	DEFINE_SCRIPTFUNC( GetNetworkIDString, "Get the player's network (i.e. Steam) ID." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGivePrimaryAmmo, "GiveAmmo", "Give this much ammo for your primary weapon" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGiveNamedItem, "GiveItem", "Give an item/weapon to the player" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGiveNamedItemWithSkin, "GiveItemWithSkin", "Give an item/weapon to the player with a skin value" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptAddUpgrade, "GiveUpgrade", "Give a weapon upgrade by name" );
	DEFINE_SCRIPTFUNC_NAMED( ScriptRemoveUpgrade, "RemoveUpgrade", "Remove a weapon upgrade by name" );
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetButtons, "GetButtonMask", "Get the player's mask of pressed buttons" )
	DEFINE_SCRIPTFUNC_NAMED( GetSurvivorSlot, "GetSurvivorSlot", "Get the player's slot" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetPlayerUserId, "GetPlayerUserId", "Get the player's userID." )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetActiveWeapon, "GetActiveWeapon", "Get the player's active weapon" )
	DEFINE_SCRIPTFUNC_NAMED( GetHealthBuffer, "GetHealthBuffer", "Get Player Health Buffer - from pills or adrenalin etc" )
	DEFINE_SCRIPTFUNC_NAMED( SetHealthBuffer, "SetHealthBuffer", "Set Player Health Buffer - from pills or adrenalin etc" )
	DEFINE_SCRIPTFUNC_NAMED( SetCurrentReviveCount, "SetReviveCount", "Set the number of times the player has been revived" )
	DEFINE_SCRIPTFUNC_NAMED( OnRevived, "ReviveFromIncap", "Revive an incapped player" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptReviveByDefibrillator, "ReviveByDefib", "Revive a dead player by defibrillator" )
	DEFINE_SCRIPTFUNC_NAMED( GetZombieClass, "GetZombieType", "If an infected, find out what type" )
	DEFINE_SCRIPTFUNC_NAMED( IsIncapacitated, "IsIncapacitated", "Is the player currently incapacitated" )
	DEFINE_SCRIPTFUNC_NAMED( IsDying, "IsDying", "Player is dying, but not dead yet" )
	DEFINE_SCRIPTFUNC_NAMED( IsDead, "IsDead", "Is the player dead" )
	DEFINE_SCRIPTFUNC_NAMED( IsHangingFromLedge, "IsHangingFromLedge", "Is the player currently hanging from a ledge" )
	DEFINE_SCRIPTFUNC_NAMED( IsGhost, "IsGhost", "Is Player a Ghost" )     // note: virtual! may have to be removed for Linux
	DEFINE_SCRIPTFUNC_NAMED( OnAdrenalineUsed, "UseAdrenaline", "Cause the effect of Adrenaline - but no HP (SetHealthBuffer for that) - this is just speed!" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptHitWithVomit, "HitWithVomit", "Cause the vomit effect and make a player IT" )
	DEFINE_SCRIPTFUNC_NAMED( EyePosition, "EyePosition", "Try and get the current eye position" )
	DEFINE_SCRIPTFUNC_NAMED( EyeAngles, "EyeAngles", "Try and get the current Eye Angles" )
	DEFINE_SCRIPTFUNC_NAMED( TryGetPathableLocationWithin, "TryGetPathableLocationWithin", "Get a pathable location within this radius" )
	DEFINE_SCRIPTFUNC_NAMED( GetSenseFlags, "GetSenseFlags", "Get the current bits for the bot sense flags" )
	DEFINE_SCRIPTFUNC_NAMED( SetSenseFlags, "SetSenseFlags", "Set the current bits for the bot sense flags - this is a SET, not an or" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptStaggerPlayer, "Stagger", "Stagger a player, optionally from a vector position" )
	DEFINE_SCRIPTFUNC( IsOnFire, "Returns whether a player is on fire" )
	DEFINE_SCRIPTFUNC( Extinguish, "Extinguish a burning player" )
	DEFINE_SCRIPTFUNC( SnapEyeAngles, "Sets the view angles." )
	DEFINE_SCRIPTFUNC_NAMED( SuppressFallingDamage, "IsSuppressingFallingDamage", "Returns true if falling damage is currently suppressed" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptSwitchToItem, "SwitchToItem", "Make the player switch to an item/weapon" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptDropItem, "DropItem", "Make the player drop an item/weapon" )
	DEFINE_SCRIPTFUNC( IsIT, "Return true if currently IT from bile" )
	DEFINE_SCRIPTFUNC( IsAdrenalineActive, "Return true if adrenaline is active" )
	DEFINE_SCRIPTFUNC( IsGettingUp, "Return true if player is currently getting up" )
	DEFINE_SCRIPTFUNC( IsImmobilized, "Return true if currently immobilized" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptIsInCombat, "IsInCombat", "Return true if currently in combat" )
	DEFINE_SCRIPTFUNC( IsOnThirdStrike, "Return true if on third-strike" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptGetSpecialInfectedDominatingMe, "GetSpecialInfectedDominatingMe", "Get the Special Infected dominating this Survivor" )
	DEFINE_SCRIPTFUNC( IsDominatedBySpecialInfected, "Return true if being dominated by a Special Infected" )
	DEFINE_SCRIPTFUNC( IsFiringWeapon, "Return true if player is firing a weapon" )
	DEFINE_SCRIPTFUNC( IsStaggering, "Return true if player is staggering" )
	DEFINE_SCRIPTFUNC( GetAliveDuration, "Returns the time the character has been alive (only valid when alive)" )
	DEFINE_SCRIPTFUNC_NAMED( ScriptHasEverBeenInjured, "HasEverBeenInjured", "Returns true if the character has ever been injured by a member of the given team" )
END_SCRIPTDESC()

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptGiveNamedItemWithSkin( const char *pszName, int nSkin )
{
	CBaseEntity *pItem = GiveNamedItem( pszName );
	CBaseAnimating *pAnimating = pItem ? pItem->GetBaseAnimating() : NULL;
	if ( pAnimating )
	{
		pAnimating->m_nSkin = nSkin;
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptSwitchToItem( const char *pszName )
{
	CBaseCombatWeapon *pWeapon = Weapon_OwnsThisType( pszName );
	if ( pWeapon )
	{
		Weapon_Switch( pWeapon );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptDropItem( const char *pszName )
{
	CBaseCombatWeapon *pWeapon = Weapon_OwnsThisType( pszName );
	if ( pWeapon )
	{
		Weapon_Drop( pWeapon, NULL, NULL );
	}
}

//--------------------------------------------------------------------------------------------------------
void IncapLog( const char *fmt, CTerrorPlayer *p1, CTerrorPlayer *p2 = NULL )
{
	const char *name1 = TheLog()->FormatPlayer( p1 );
	const char *name2 = TheLog()->FormatPlayer( p2 );
	CFmtStr full( fmt, name1, name2 );
	UTIL_LogPrintf( "(INCAP) %s\n", full.Access() );
	DevMsg( 2, "(INCAP) %s\n", full.Access() );
}

//--------------------------------------------------------------------------------------------------------
bool FindNearbySpawnSpot( CTerrorPlayer *player, Vector *spawnPos, int teamNumber, bool crouched, float range );

//--------------------------------------------------------------------------------------------------------
extern ConVar sv_pushaway_max_force;
extern ConVar sv_pushaway_min_force;
extern ConVar sv_pushaway_force;
extern ConVar sv_turbophysics;
extern ConVar sv_turbophysics_shadow;

extern ConVar tauntfrequency;
extern ConVar flashlight;
extern ConVar TongueRange;
extern ConVar nav_show_light_intensity;
extern ConVar DirectorNoSpecials;
extern ConVar DirectorSpectateSpecials;
extern ConVar ZombieVomitFadeStart;
extern ConVar ZombieSpawnSafetyRange;
extern ConVar ZombieFinaleSpawnSafetyRange;
extern ConVar DirectorReadyRadius;
extern ConVar SurvivorBotFriendlyFire;
extern ConVar mp_logdetail;

ConVar motd_enabled( "motd_enabled", "1", FCVAR_RELEASE, "Toggles whether or not to show the MOTD to clients when they connect." );

ConVar SurvivorDeathAnims( "survivor_death_anims", "0" );
ConVar survivor_respawn_with_guns( "survivor_respawn_with_guns", "1", 0, "0: Just a pistol, 1: Downgrade of last primary weapon, 2: Last primary weapon." );

ConVar BurnRate( "z_burn_rate", "0.01", FCVAR_NONE, "How fast the burn effect grows on burning players" );
ConVar BurnMax( "z_burn_max",	"0.85", FCVAR_NONE, "Max amount for the burn effect" );

ConVar BBQRate( "z_bbq_rate", "0.005", FCVAR_NONE, "How fast the bbq effect grows on burning players" );
ConVar BBQMin( "z_bbq_min",	"0.0", FCVAR_NONE, "Min amount for the bbq effect" );

ConVar ZombieInfectedFlashlight( "z_infected_flashlight", "1", FCVAR_CHEAT );

ConVar ZombiePush( "survivor_push", "0", FCVAR_CHEAT );

ConVar ZombieHunterLungeStaggerTime( "z_hunter_lunge_stagger_time","1", FCVAR_CHEAT );

ConVar ZombiePounceStumbleRadius("z_pounce_stumble_radius", "0", FCVAR_NONE, "Radius of the stumble effect when a hunter pounces on someone" );
ConVar ZombiePounceStumbleForce("z_pounce_stumble_force", "5", FCVAR_CHEAT, "Force of the stumble effect when a hunter pounces on someone" );
ConVar ZombiePounceShakeAmplitude( "z_pounce_shake_amplitude", "4" );
ConVar ZombiePounceShakeDuration( "z_pounce_shake_duration", "1.5" );
ConVar ZombiePounceShakeRadius( "z_pounce_shake_radius", "250" );

ConVar ZombieVomitHitPitchMin( "z_vomit_hit_pitch_min","-15", FCVAR_CHEAT );
ConVar ZombieVomitHitPitchMax( "z_vomit_hit_pitch_max","15", FCVAR_CHEAT );
ConVar ZombieVomitHitYawMin( "z_vomit_hit_yaw_min","-10", FCVAR_CHEAT );
ConVar ZombieVomitHitYawMax( "z_vomit_hit_yaw_max","10", FCVAR_CHEAT );

ConVar ZombieDebugFog( "z_debug_fog", "0", FCVAR_CHEAT );
ConVar ZombieDiscardMinRange( "z_discard_min_range", "1000", FCVAR_CHEAT, "Don't relocate PZs closer than this regardless of flow distance" );

ConVar ZombieFrustration( "z_frustration", "1", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieFrustrationSpawnDelay( "z_frustration_spawn_delay", "10", FCVAR_CHEAT );
ConVar ZombieFrustrationLOSDelay( "z_frustration_los_delay", "2", FCVAR_CHEAT );
ConVar ZombieFrustrationLifetime( "z_frustration_lifetime", "20", FCVAR_CHEAT, "Frustration will accumulate for this many seconds before forcing an AI tank takeover" );

ConVar ZombieRespawnInterval( "z_respawn_interval", "10", FCVAR_CHEAT, "Infected can try a respawn within this many seconds of spawning" );
ConVar ZombieRespawnDistance( "z_respawn_distance", "100", FCVAR_CHEAT, "Infected can try a respawn within this far of their original spawn" );

ConVar ZombieDamageScreenFadeAlpha( "z_damage_screen_fade_alpha", "30", FCVAR_NONE );
ConVar ZombieDamageScreenFadeDuration( "z_damage_screen_fade_duration", "0.5", FCVAR_NONE );

ConVar SurvivorModelSelection( "survivor_model_selection", "-1", FCVAR_NONE );
ConVar SurvivorNoPounceOrTongue( "survivor_no_pounce_or_hang", "0", FCVAR_CHEAT );
ConVar SurvivorKnockdownRoll( "survivor_knockdown_roll", "-20", FCVAR_CHEAT );
ConVar SurvivorDamageSpeedFactor( "survivor_damage_speed_factor", "0.25f", FCVAR_CHEAT, "How much a Survivor is slowed when hit by an Infected" );

ConVar SurvivorLedgeScalesHealth( "survivor_ledge_scales_health", "1", FCVAR_CHEAT );
ConVar ZombieRestrictTeamChange( "z_restrict_team_change", "0", FCVAR_CHEAT );
ConVar ZombieShowLastArea( "z_show_last_area", "0", FCVAR_CHEAT, "Draws a line from each player to the center of their last known nav area" );
ConVar ZombieLastManRunInterval( "z_last_man_run_interval", "3", FCVAR_CHEAT );
ConVar ZombieRunExertionInterval( "z_run_exertion_interval", "1", FCVAR_CHEAT );

ConVar SurvivorDebugInCombat( "survivor_debug_in_combat", "0", FCVAR_CHEAT );

ConVar BoomerShoveMin( "z_exploding_shove_min", "4", FCVAR_CHEAT );
ConVar BoomerShoveMax( "z_exploding_shove_max", "5", FCVAR_CHEAT );
ConVar BoomerShoveInterval( "z_exploding_shove_interval", "10", FCVAR_CHEAT );
ConVar BoomerNearDist( "z_boomer_near_dist", "180", FCVAR_CHEAT );

ConVar ZombieLungePush( "z_zombie_lunge_push", "0", FCVAR_CHEAT, "Does the zombie lunge push players?" );

extern ConVar versus_shove_hunter_fov;
extern ConVar versus_shove_hunter_fov_pouncing;

ConVar IntensityEnemyDeathFarRange( "intensity_enemy_death_far_range", "500", FCVAR_CHEAT );
ConVar IntensityEnemyDeathNearRange( "intensity_enemy_death_near_range", "150", FCVAR_CHEAT );

ConVar ClearAreaRange( "z_clear_area_range", "300", FCVAR_CHEAT );

ConVar ZombieMinionAimTolerance( "z_minion_aim_tolerance", "0.05", FCVAR_CHEAT );
ConVar ZombieMinionLimit( "z_minion_limit", "3", FCVAR_CHEAT );

ConVar ZombieCullTimeout( "z_cull_timeout", "5", FCVAR_CHEAT, "Grace period before player zombie is culled for being too far away" );

ConVar ZombieVomit( "z_vomit", "1", FCVAR_CHEAT );

extern ConVar ZombieNoiseLevelMax;
extern ConVar ZombieNoiseLevelHoldTime;
extern ConVar ZombieNoiseLevelFadeRate;
ConVar ZombieNoiseLevelFootstep("z_noise_level_footstep", "135", FCVAR_CHEAT, "How much noise we make with a footstep." );
ConVar ZombieNoiseLevelDisplay("z_noise_level_display", "0", FCVAR_CHEAT, "Show noise levels on players?" );
ConVar ZombieNoiseLevelVocalize("z_noise_level_vocalize", "135", FCVAR_CHEAT, "How much noise we make when we say things." );

ConVar ZombieReloadChatterShotgunInterval( "z_reload_chatter_shotgun_interval", "10", FCVAR_CHEAT );
ConVar ZombieReloadChatterShotgunAmmoThreshold( "z_reload_chatter_shotgun_ammo_threshold", "6", FCVAR_CHEAT, "Players don't say \"Reloading\" when reloading a shotgun that has this many shells already" );
ConVar ZombieReloadChatterIntensity( "z_reload_chatter_intensity", "0.25", FCVAR_CHEAT, "Intensity level at which players start saying \"Reloading\"" );
ConVar ZombieReloadChatterRecentEnemy( "z_reload_chatter_recent_enemy", "1.5", FCVAR_CHEAT, "An enemy needs to have been seen this recently to say \"Reloading\"" );
ConVar ZombieReloadChatterNearbyFriendRange( "z_reload_chatter_nearby_friend_range", "600", FCVAR_CHEAT, "A friend needs to be this close to say\"Reloading\"" );
ConVar ZombieReloadChatterDebug("z_reload_chatter_debug","0",FCVAR_CHEAT,"Should we give devtext explanations of why we didn't say \"Reloading\"?");

ConVar SurvivorCalmWeaponDelay( "survivor_calm_weapon_delay", "5", FCVAR_CHEAT, "survivors are not calm for this many seconds after firing" );
ConVar SurvivorCalmDamageDelay( "survivor_calm_damage_delay", "5", FCVAR_CHEAT, "survivors are not calm for this many seconds after taking damage" );
ConVar SurvivorCalmIntensity( "survivor_calm_intensity", "0.25", FCVAR_CHEAT, "survivors are not calm if their intensity level is above this point" );
ConVar SurvivorCalmRecentEnemyDelay( "survivor_calm_recent_enemy_delay", "5", FCVAR_CHEAT, "survivors are not calm for this many seconds after seeing an enemy" );
ConVar SurvivorCalmNoFlashlight( "survivor_calm_no_flashlight", "1", FCVAR_CHEAT, "survivors are not calm if they have their flashlight on, to keep the weapon pointing along the flashlight beam" );
ConVar SurvivorCalmDeployDelay( "survivor_calm_deploy_delay", "2", FCVAR_CHEAT, "survivors are not calm for this many seconds after switching weapons" );

ConVar SurvivorDebugActiveAreaSet( "survivor_debug_active_area_set", "0", FCVAR_CHEAT );
ConVar SurvivorDebugVisibility( "survivor_debug_visibility", "0", FCVAR_CHEAT );

ConVar ZombiePlayerZombieLandDelay( "z_player_zombie_land_delay", "0.5", FCVAR_CHEAT );

ConVar ZombieGhostCooldown( "z_ghost_cooldown", "0" );
ConVar ZombieGhostMinSpawnTime( "z_ghost_delay_minspawn", "3", FCVAR_REPLICATED );
ConVar ZombieGhostRunnerSpawnMultiplierDist( "z_ghost_runner_spawn_multiplier_dist", "3000", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar ZombieGhostRunnerSpawnMultiplier( "z_ghost_runner_spawn_multiplier", "0.5", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar ZombieGhostGroupSpawn( "z_ghost_group_spawn", "1", FCVAR_NONE, "Should ghosts all spawn at once instead of a set time after death?" );
ConVar ZombieGhostsSpawnInStart( "z_ghost_spawn_in_start", "0", FCVAR_CHEAT, "Allow ghosts to materialize while players are in the start area" );
ConVar ZombieGhostTravelDistance( "z_ghost_travel_distance", "1000", FCVAR_CHEAT, "Ghosts this far away from survivors in travel distance can materialize regardless of linear distance from survivors" );
ConVar ZombieGhostOfferSpawnSafetyTime( "z_ghost_offer_spawn_safety_time", "20", FCVAR_NONE, "Ghost offers don't go to ghosts who spawn sooner than this" );
ConVar ZombieGhostOfferAcceptanceTime( "z_ghost_offer_acceptance_time", "0", FCVAR_NONE, "Ghosts who accept offers extend their timers to this much" );
ConVar ZombieGhostDuration( "z_ghost_duration", "1", FCVAR_NONE, "dead PZs will become ghosts when they are this close to being able to spawn" );
ConVar ZombieGhostSpawnDistance( "z_ghost_spawn_distance", "300", FCVAR_NONE, "ghosts will be placed this far ahead of survivors when they cross the line of scrimmage" );
extern ConVar ZombieScrimmageCreepDelay;
ConVar ZombieScrimmageSphere( "z_scrimmage_sphere", "1" );
extern ConVar ZombieGhostFinaleSpawnInterval;
extern ConVar ZombieGhostCheckpointSpawnInterval;
extern ConVar ZombieGhostSpawnInterval;
extern ConVar ZombieGhostAheadFlow;
ConVar ZombieGhostLineOfScrimmageNear( "z_ghost_line_of_scrimmage_near", "1000" );
ConVar ZombieGhostLineOfScrimmageFar( "z_ghost_line_of_scrimmage_far", "2000" );
ConVar ZombieGhostLineOfScrimmageThreatBonus( "z_ghost_line_of_scrimmage_threat_bonus", "1000" );
ConVar ZombieGhostLOSExpectedProgress( "z_ghost_los_expected_progress", "1500" );
ConVar ZombieGhostLineOfScrimmageSafety( "z_ghost_line_of_scrimmage_safety", "10", FCVAR_NONE, "If the survivors are this close to the checkpoint, allow ghosts based on time" );

ConVar ZombieDebugSpawnAhead( "z_debug_spawn_ahead", "0", FCVAR_CHEAT );
ConVar DirectorAFKTimeout( "director_afk_timeout", "45", FCVAR_NOTIFY, "Humans idle longer than this many seconds will be forced to spectator mode" );

ConVar FriendlyFireForgiveness( "z_friendly_fire_forgiveness", "1", FCVAR_CHEAT, "Ignore friendly fire that appears to be unintentional." );

ConVar vs_score_pp_health( "vs_score_pp_health", "0.5", FCVAR_NONE );
ConVar vs_score_pp_healthbuffer( "vs_score_pp_healthbuffer", "0.25", FCVAR_NONE );
ConVar vs_max_team_switches( "vs_max_team_switches", "1", FCVAR_CHEAT );
ConVar vs_survivor_damage_reduction( "vs_survivor_damage_reduction", "0.8", FCVAR_CHEAT );

ConVar z_versus_boomer_limit( "z_versus_boomer_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_versus_smoker_limit( "z_versus_smoker_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_versus_hunter_limit( "z_versus_hunter_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_versus_charger_limit( "z_versus_charger_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_versus_spitter_limit( "z_versus_spitter_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_versus_jockey_limit( "z_versus_jockey_limit", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar z_max_survivor_damage( "z_max_survivor_damage", "300" );
ConVar z_hunter_max_pounce_bonus_damage( "z_hunter_max_pounce_bonus_damage", "24", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

ConVar z_special_burn_dmg_scale( "z_special_burn_dmg_scale", "3", FCVAR_CHEAT );

ConVar adrenaline_revive_speedup( "adrenaline_revive_speedup", "0.5", FCVAR_CHEAT | FCVAR_GAMEDLL, "Percent of normal revive duration to use when affected by Adrenaline", true, 0.01, true, 1.0 );
ConVar incendiary_ammo_burn_time( "incendiary_ammo_burn_time", "4.0", FCVAR_CHEAT | FCVAR_GAMEDLL, "Time to burn when hit by incendiary ammo" );

ConVar precache_all_survivors( "precache_all_survivors", "0", FCVAR_CHEAT );

extern ConVar PainPillsHealthValue;
ConVar sv_healing_gnome_replenish_rate( "sv_healing_gnome_replenish_rate", "1.5", FCVAR_CHEAT | FCVAR_GAMEDLL );

// CAB: Testing the finale ghost spawn reduction. 
ConVar ZombieFinaleSpawnSafetyRangeOverride( "z_finale_spawn_safety_range_override", "0.0", FCVAR_NONE );

void MaxPlayerZombieCallback( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef varRef( var );
	int newValue = varRef.GetInt();
	if ( TheZombieManager ) // TODO: && TheZombieManager->IsServerActive() )
	{
		EnsureTeamSize ensureTeamSize( TEAM_ZOMBIE, TEAM_SPECTATOR, newValue );
		ensureTeamSize.OnEndIteration( ForEachPlayer( ensureTeamSize ) );
	}
}
void MaxSurvivorCallback( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef varRef( var );
	int newValue = varRef.GetInt();
	if ( TheZombieManager ) // TODO: && TheZombieManager->IsServerActive() )
	{
		EnsureTeamSize ensureTeamSize( TEAM_SURVIVOR, TEAM_SPECTATOR, newValue );
		ensureTeamSize.OnEndIteration( ForEachPlayer( ensureTeamSize ) );
	}
}
ConVar ZombieSurvivorLimit( "survivor_limit", "4", FCVAR_NOTIFY, "Max # of survivors", true, 1, true, 4, MaxSurvivorCallback );

ConVar ZombieStateDebug( "z_state_debug", "0", FCVAR_CHEAT, "Gives feedback on current zombie state.");
ConVar ZombieAlertDot( "z_alert_dot", "0.3", FCVAR_CHEAT );

ConVar SurvivorIncapacitatedMaxFallDamage( "survivor_incap_max_fall_damage", "200", 0, "Taking falling damage greater than this will kill survivors outright instead of incapacitating them" );
ConVar SurvivorIncapacitatedHealth( "survivor_incap_health", "300", FCVAR_REPLICATED );
ConVar SurvivorIncapacitatedDecayRate( "survivor_incap_decay_rate", "3" );
ConVar SurvivorIncapacitatedTonguedDecayRate( "survivor_incap_tongued_decay_rate", "12" );
ConVar SurvivorIncapacitatedHopelessDecayRate( "survivor_incap_hopeless_decay_rate", "12", 0, "If all survivors are incapacitated, their health decays at this speed" );
ConVar survivor_revive_health( "survivor_revive_health", "30", FCVAR_CHEAT, "How much temp health you get revived with." );
ConVar SurvivorReviveDuration( "survivor_revive_duration", "5", FCVAR_CHEAT );
extern ConVar SurvivorReviveContinuousFire;
extern ConVar SurvivorReviveAfterDrag;
extern ConVar SurvivorDragContinuousFire;

// defines duplicated in TerrorPlayerThinks.cpp
#define INCAPACITATED_DECAY_INTERVAL 1.0f
#define REVIVE_KEY_MASK	(IN_ATTACK | IN_USE)
#define DRAG_KEY_MASK (IN_ATTACK2)

extern ConVar SurvivorLedgeGrabHealth;
ConVar SurvivorLedgeGrabGroundCheckTime( "survivor_ledge_grab_ground_check_time", "3.0", FCVAR_CHEAT );

ConVar SurvivorIntensityDecayThreatRange( "survivor_intensity_decay_threat_range", "750", FCVAR_CHEAT );
ConVar SurvivorStunImmunityDuration( "survivor_stun_immunity_duration", "0", FCVAR_CHEAT );
ConVar SurvivorMaxLungeStaggerDistance( "survivor_max_lunge_stagger_distance", "30", FCVAR_CHEAT, "Max distance a stationary, crouched survivor can stagger after being lunged." );
ConVar SurvivorMinLungeStaggerSpeed( "survivor_min_lunge_stagger_speed", "50", FCVAR_CHEAT, "Hunters must be lunging this fast to stagger a survivor." );
ConVar SurvivorMaxLungeStaggerSpeed( "survivor_max_lunge_stagger_speed", "220", FCVAR_CHEAT, "Hunters lunging this fast stagger survivors with full power." );
ConVar SurvivorMaxTongueStaggerDuration( "survivor_max_tongue_stagger_duration", "1.5", FCVAR_CHEAT );
ConVar SurvivorMaxTongueStaggerDistance( "survivor_max_tongue_stagger_distance", "200", FCVAR_CHEAT );
ConVar SurvivorMaxTugDistance( "survivor_max_tug_distance", "300", FCVAR_CHEAT );
ConVar SurvivorMaxTugDuration( "survivor_max_tug_duration", "1.5", FCVAR_CHEAT );
ConVar SurvivorDragType( "survivor_drag_type", "0", FCVAR_CHEAT, "0: no dragging, 1: short tug, 2: continuous drag" );

ConVar SurvivorIntensityRecentEnemyDuration( "survivor_intensity_recent_enemy_duration", "5", FCVAR_CHEAT );

extern ConVar SurvivorItDuration;

ConVar ZombieBurningLifetime( "z_burning_lifetime", "30", FCVAR_CHEAT, "Number of seconds a burning zombie takes to crisp" );
ConVar z_tank_autoshotgun_dmg_scale( "z_tank_autoshotgun_dmg_scale", "0.85", FCVAR_CHEAT, "percent damage taken by the tank from the autoshotgun" );	
ConVar z_tank_grenade_launcher_dmg_scale( "z_tank_grenade_launcher_dmg_scale", "3.0", FCVAR_CHEAT, "percent increase in damage done to the tank by grenade launcher" );

ConVar tank_burn_duration( "tank_burn_duration", "75", FCVAR_CHEAT, "Number of seconds a burning Tank takes to die in easy, normal, versus and survival", true, 1, false, 0 );
ConVar tank_burn_duration_hard( "tank_burn_duration_hard", "80", FCVAR_CHEAT, "Number of seconds a burning Tank takes to die in hard", true, 1, false, 0 );
ConVar tank_burn_duration_expert( "tank_burn_duration_expert", "85", FCVAR_CHEAT, "Number of seconds a burning Tank takes to die in expert", true, 1, false, 0 );

ConVar ZombieHulkDamageSlowMinRange( "z_tank_damage_slow_min_range", "200", FCVAR_CHEAT, "Range at which Tank is slowed by gunfire" );
ConVar ZombieHulkDamageSlowMaxRange( "z_tank_damage_slow_max_range", "400", FCVAR_CHEAT, "Range at which Tank is slowed by gunfire" );
ConVar ZombieHulkIncapacitatedHealth( "z_tank_incapacitated_health", "5000", FCVAR_CHEAT, "Health Tank starts with in death throes.");
ConVar ZombieHulkIncapacitatedDecayRate( "z_tank_incapacitated_decay_rate", "1", FCVAR_CHEAT, "How much health a dying Tank loses each update.");
ConVar ZombieHulkGrenadeDamage( "z_tank_grenade_damage", "750", FCVAR_CHEAT, "How much damage a Tank takes from a grenade.");
ConVar ZombieHulkGrenadeSlowdown( "z_tank_grenade_slowdown", "0", FCVAR_CHEAT, "The speed setting put on a Tank when hit by a grenade.");
ConVar ZombieHulkMaxStaggerDistance( "z_tank_max_stagger_distance", "400", FCVAR_CHEAT, "Max distance a Tank staggers when hurt by a grenade." );
ConVar ZombieHulkMaxStaggerDuration( "z_tank_max_stagger_duration", "6", FCVAR_CHEAT, "Max time a Tank staggers when hit by a grenade." );
ConVar ZombieHulkMaxStaggerFadeDuration( "z_tank_max_stagger_fade_duration", "6", FCVAR_CHEAT, "Fade in time when a Tank is staggered by a grenade." );
ConVar ZombieHulkStaggerFadeDuration( "z_tank_stagger_fade_duration", "3", FCVAR_CHEAT, "How long the screen fade lasts when a Tank is hit by a grenade." );
ConVar ZombieHulkStaggerFadeAlpha( "z_tank_stagger_fade_alpha", "192", FCVAR_CHEAT, "How opaque the screen fade is when a Tank is hit by a grenade." );
ConVar ZombieHulkHasSpecialBlood( "z_tank_has_special_blood", "0", FCVAR_CHEAT, "Does the Tank get his own blood effect instead of the normal infected one?");
ConVar ZombieMaxStaggerDuration( "z_max_stagger_duration", "6", FCVAR_CHEAT, "Max time a PZ staggers when bashed by a survivor." );
ConVar ZombieHunterPounceStaggerDuration( "z_max_hunter_pounce_stagger_duration", "0.5", FCVAR_CHEAT, "Max time a PZ staggers when bashed by a survivor that was pounced by said hunter." );
ConVar ZombieTankFootstepShakeAmplitude( "z_tank_footstep_shake_amplitude", "5" );
ConVar ZombieTankFootstepShakeDuration( "z_tank_footstep_shake_duration", "2" );
ConVar ZombieTankFootstepShakeRadius( "z_tank_footstep_shake_radius", "750" );
ConVar ZombieTankFootstepShakeInterval( "z_tank_footstep_shake_interval", "0.4" );

ConVar ZombieSpectatorNightVision( "z_spec_nightvision", "1", FCVAR_REPLICATED, "In-eye spectators will see 0=no glow, 1=normal glow, 2=weak glow" );

ConVar ZombieDeafenRadiusOne( "z_deafen_radius_one", "100", FCVAR_CHEAT );
ConVar ZombieDeafenRadiusTwo( "z_deafen_radius_two", "150", FCVAR_CHEAT );
ConVar ZombieDeafenRadiusThree( "z_deafen_radius_three", "200", FCVAR_CHEAT );

ConVar ZombieExplodingInnerRadius( "z_exploding_inner_radius", "130" );
ConVar ZombieExplodingOuterRadius( "z_exploding_outer_radius", "200" );
ConVar ZombieExplodingForce("z_exploding_force", "5000" );

ConVar ZombieClawHitPitchMin("z_claw_hit_pitch_min","-20", FCVAR_CHEAT);
ConVar ZombieClawHitPitchMax("z_claw_hit_pitch_max","20", FCVAR_CHEAT);
ConVar ZombieClawHitYawMin("z_claw_hit_yaw_min","-20", FCVAR_CHEAT);
ConVar ZombieClawHitYawMax("z_claw_hit_yaw_max","20", FCVAR_CHEAT);

ConVar ZombiePounceDamageDelay( "z_pounce_damage_delay", "1", FCVAR_CHEAT );
ConVar ZombiePounceDamageInterval( "z_pounce_damage_interval", "0.5", FCVAR_CHEAT );
ConVar ZombiePounceDamageInterrupt( "z_pounce_damage_interrupt", "50", FCVAR_CHEAT, "Taking this much damage interrupts a pounce attempt" );
ConVar ZombiePounceDamage( "z_pounce_damage", "5", FCVAR_CHEAT );
ConVar ZombiePounceAllowPartialHidden( "z_pounce_allow_partial_hidden", "1", FCVAR_CHEAT );
ConVar ZombiePounceSilenceRange( "z_pounce_silence_range", "500", FCVAR_CHEAT );

ConVar ZombieJockeyRideDamageDelay( "z_jockey_ride_damage_delay", "1.0", FCVAR_CHEAT );
ConVar ZombieJockeyRideDamageInterval( "z_jockey_ride_damage_interval", "1.0", FCVAR_CHEAT );
ConVar ZombieJockeyRideDamage( "z_jockey_ride_damage", "4", FCVAR_CHEAT );

ConVar ZombieJockeyStaggerSpeed( "z_jockey_stagger_speed", "2.0", FCVAR_CHEAT );
ConVar ZombieJockeyStaggerAmount( "z_jockey_stagger_amount", "0.0", FCVAR_CHEAT ); // 400 is a pretty big stagger
ConVar ZombieJockeySpeedBlend( "z_jockey_speed_blend", "2.0", FCVAR_CHEAT );

ConVar ZombieJockeyControlVariance( "z_jockey_control_variance", "0.7", FCVAR_CHEAT ); // the degree to which control swings back and forth (a value of 50 will cause 25->75 swings, or 10->60 swings, etc)
ConVar ZombieJockeyControlMin( "z_jockey_control_min", "0.8", FCVAR_CHEAT );  // average amount of control a jockey has when victim is at full health
ConVar ZombieJockeyControlMax( "z_jockey_control_max", "0.8", FCVAR_CHEAT );  // average amount of control a jockey has when the victim is at min health

ConVar ZombieJockeyLeapAgainTimer( "z_jockey_leap_again_timer", "5.0", FCVAR_CHEAT, "How long after a dismount before the jockey can leap again." );

ConVar ZombieThrottleHitIntervalEasy( "z_throttle_hit_interval_easy", "0.5", FCVAR_CHEAT, "Minimum time between damaging a Survivor from a mob" );			// 1*2 = 2 dmg/sec
ConVar ZombieThrottleHitIntervalNormal( "z_throttle_hit_interval_normal", "0.33", FCVAR_CHEAT, "Minimum time between damaging a Survivor from a mob" );		// 2*3 = 6 dmg/sec
ConVar ZombieThrottleHitIntervalHard( "z_throttle_hit_interval_hard", "0.5", FCVAR_CHEAT, "Minimum time between damaging a Survivor from a mob" );			// 5*2 = 10 dmg/sec
ConVar ZombieThrottleHitIntervalExpert( "z_throttle_hit_interval_expert", "1", FCVAR_CHEAT, "Minimum time between damaging a Survivor from a mob" );		// 20*1 = 20 dmg/sec

#define MAX_COMMON_DAMAGE_EASY			2.0		// If we change common hit damage, or the throttle values above, recalculate these
#define MAX_COMMON_DAMAGE_NORMAL		6.0
#define MAX_COMMON_DAMAGE_HARD			10.0
#define MAX_COMMON_DAMAGE_IMPOSSIBLE	20.0

ConVar ZombieHitFromBehindFactor( "z_hit_from_behind_factor", "0.5", FCVAR_CHEAT, "Damage multiplier if zombie hits Survivor from behind" );
ConVar ZombieHitFromBehindCosine( "z_hit_from_behind_cosine", "0.0", FCVAR_CHEAT );

ConVar ZombieHitChainsawerFactor( "z_hit_chainsawer_factor", "0.5", FCVAR_CHEAT, "Damage multiplier if zombie hits someone using a chainsaw" );

ConVar ZombieHitIncapFactorEasy( "z_hit_incap_factor_easy", "0.1", FCVAR_CHEAT, "Damage multiplier if zombie hits incapacitated Survivor" );
ConVar ZombieHitIncapFactorNormal( "z_hit_incap_factor_normal", "1.0", FCVAR_CHEAT, "Damage multiplier if zombie hits incapacitated Survivor" );
ConVar ZombieHitIncapFactorHard( "z_hit_incap_factor_hard", "1.0", FCVAR_CHEAT, "Damage multiplier if zombie hits incapacitated Survivor" );
ConVar ZombieHitIncapFactorExpert( "z_hit_incap_factor_expert", "1.0", FCVAR_CHEAT, "Damage multiplier if zombie hits incapacitated Survivor" );

ConVar ZombieExplodingSplat( "z_exploding_splat", "50", FCVAR_CHEAT, "Boomers splat instead of making a thud when taking this much falling damage" );
ConVar ZombieExplodingSplatRadius( "z_exploding_splat_radius", "200", FCVAR_CHEAT, "Boomers splattering on the ground make survivors inside this radius it" );

ConVar MusicLargeAreaRevealThreshold( "music_large_area_reveal_threshold", "500000", FCVAR_CHEAT, "How much new area must be revealed to trigger the reveal music" );
//ConVar MusicLargeAreaRevealThreshold( "music_large_area_reveal_threshold", "20000", FCVAR_CHEAT, "How much new area must be revealed to trigger the reveal music" );
//ConVar MusicSmallAreaRevealThreshold( "music_small_area_reveal_threshold", "10000", FCVAR_CHEAT, "How little new area must be revealed to trigger the reveal music" );

ConVar survivor_lazy_active_set( "survivor_lazy_active_set", "1", FCVAR_CHEAT );

ConVar tp_schedule_post_think( "tp_schedule_post_think", "1", FCVAR_CHEAT, "Schedule post-think operations to run at 10hz" );

ConVar god( "god", "0", FCVAR_CHEAT | FCVAR_NOTIFY, "Survivors don't take damage" );
extern ConVar buddha;

extern ConVar ZombiePlayerZombieDebug;
extern ConVar ZombieSurvivorRespawnHealth;
extern ConVar z_splatterdistance;
extern ConVar ZombieLungeAttackDelay;
extern ConVar TongueRange;
extern ConVar TongueConeDegrees;
extern ConVar TongueChokeDamageInterval;
extern ConVar SurvivorFogVocalizePercent;

extern ConVar ZombieLeapIntervalPostIncap;
extern ConVar ZombieLeapIntervalPostRide;

ConVar versus_shove_jockey_fov_leaping( "versus_shove_jockey_fov_leaping", "45", FCVAR_REPLICATED | FCVAR_CHEAT, "Angle that survivor shove will hit jockeys while leaping" );

ConVar ZombieFinaleGhostWarpToSurvivor( "z_finale_ghost_player_spawn_on_survivor", "1", FCVAR_CHEAT, "If set to zero, ghost spawn warping in finale's put the ghost out of the world\ninstead of cycling through survivors." );

//--------------------------------------------------------------------------------------------------------
static void SpecFilterChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );
	if ( FStrEq( c.GetString(), "any" ) )
		return;	// "any" is valid

	if ( FStrEq( c.GetString(), "human" ) )
		return;

	if ( FStrEq( c.GetString(), "bot" ) )
		return;

	if ( FStrEq( c.GetString(), "survivor" ) )
		return;

	if ( FStrEq( c.GetString(), "infected" ) )
		return;

	c.SetValue( pOldValue );	// revert the invalid value
}
ConVar spec_filter( "spec_filter", "any", FCVAR_NONE, "Spectate a subset of all players (any|human|bot|survivor|infected)", SpecFilterChanged );
ConVar spec_filter_infected( "spec_filter_infected", "any", FCVAR_NONE, "Spectate filter for infected players (any|human|bot|survivor|infected)", SpecFilterChanged );
ConVar spec_filter_survivors( "spec_filter_survivors", "survivor", FCVAR_NONE, "Spectate filter for survivor players (any|human|bot|survivor|infected)", SpecFilterChanged );

bool IsCharacterUsedByTransitioningPlayer( SurvivorCharacterType character );

const char *SurvivorPlayerModelStrings[ NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ] =
{
	"models/survivors/survivor_gambler.mdl",
	"models/survivors/survivor_producer.mdl",
	"models/survivors/survivor_coach.mdl",
	"models/survivors/survivor_mechanic.mdl",
	"models/survivors/survivor_namvet.mdl",
	"models/survivors/survivor_teenangst.mdl",
	"models/survivors/survivor_biker.mdl",
	"models/survivors/survivor_manager.mdl",
};
CUtlVectorInitialized< const char * > SurvivorModels( SurvivorPlayerModelStrings, NUM_SURVIVOR_CHARACTERS_INCL_L4D1 );

const char *SurvivorLightPlayerModelStrings[ NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ] =
{
	"",
	"",
	"",
	"",
	"",
	"models/survivors/survivor_teenangst_light.mdl",
	"models/survivors/survivor_biker_light.mdl",
	"models/survivors/survivor_manager_light.mdl",
};
CUtlVectorInitialized< const char * > SurvivorModelsLight( SurvivorLightPlayerModelStrings, NUM_SURVIVOR_CHARACTERS_INCL_L4D1 );

CUtlVector< const char * > InfectedModels[NUM_ZOMBIE_CLASSES];

static CGameString infoSurvivorRescueStr( "info_survivor_rescue" );
static CGameString pointDeathfallCameraStr( "point_deathfall_camera" );


//--------------------------------------------------------------------------------------------------------
int g_nTerrorPlayers;

bool CTerrorPlayer::gm_bChangingTeamFromZombie;
bool CTerrorPlayer::gm_bBeingCulled;


//--------------------------------------------------------------------------------------------------------
class CTraceFilterSkipTeam : public CTraceFilterSimple
{
	int m_teamNumber;
public:
	CTraceFilterSkipTeam( const IHandleEntity *passentity, int collisionGroup, int teamNumber )
		: CTraceFilterSimple( passentity, collisionGroup )
	{
		m_teamNumber = teamNumber;
	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
			if ( !pEntity )
				return false;

			return pEntity->GetTeamNumber() != m_teamNumber;
		}

		return false;
	}
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFootstep( const Vector& origin, bool leftFoot, bool jumping )
{
	if ( IsA( ZOMBIE_TANK ) && m_shakeTimer.IsElapsed() && IsRunning() )
	{
		// Tanks are large - shank other player's view
		CUtlVector< CBasePlayer * > ignore;
		ignore.AddToTail( this );
		UTIL_ScreenShake( GetAbsOrigin(), ZombieTankFootstepShakeAmplitude.GetFloat(), 150.0, ZombieTankFootstepShakeDuration.GetFloat(), ZombieTankFootstepShakeRadius.GetFloat(), SHAKE_START, false, &ignore );

		m_shakeTimer.Start( ZombieTankFootstepShakeInterval.GetFloat() );
	}

	if ( jumping || IsRunning() )
	{
		CreateNoise( ZombieNoiseLevelFootstep.GetFloat() );
	}
}


//--------------------------------------------------------------------------------------------------------
float TankMovementDrag( float distance )
{
	float minDistance = ZombieHulkDamageSlowMinRange.GetFloat();
	float maxDistance = ZombieHulkDamageSlowMaxRange.GetFloat();

	if ( distance > maxDistance )
	{
		// No drag from too far away
		return 0.0f;
	}
	else if ( distance > minDistance )
	{
		// Sloped drag amount in the middle
		return 1.0f - ( distance - minDistance ) / ( maxDistance - minDistance );
	}

	return 1.0f;
}


//--------------------------------------------------------------------------------------------------------
static const char *s_giveArguments[] =
{
	"ammo",
	"health"
};


int StringSortFunc( const void *p1, const void *p2 ) 
{
	const char *psz1 = (const char *)p1;
	const char *psz2 = (const char *)p2;

	return ( Q_strcmp( psz1, psz2 ) );
}

//--------------------------------------------------------------------------------------------------------
int GiveAutocomplete( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	char commandName[COMMAND_COMPLETION_ITEM_LENGTH];
	const char *firstSpace = V_strstr( partial, " " );
	if ( !firstSpace )
	{
		return 0;
	}

	int commandLength = firstSpace - partial;
	V_StrSlice( partial, 0, commandLength, commandName, sizeof( commandName ) );

	int numMatches = 0;
	partial += commandLength + 1;
	int partialLength = Q_strlen( partial );

	// match generic items like "ammo" and "health"
	for( unsigned int i=0; i<ARRAYSIZE(s_giveArguments); ++i )
	{
		if ( !Q_strnicmp( s_giveArguments[i], partial, partialLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ numMatches++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", commandName, s_giveArguments[i] );

			// Make sure we don't try to return too many place names
			if ( numMatches == COMMAND_COMPLETION_MAXITEMS )
				return numMatches;
		}
	}

	// match weapon names
	for( unsigned int i=WEAPON_NONE+1; i<FIRST_FAKE_WEAPON; ++i )
	{
		const char *pszWeaponAlias = WeaponIDToAlias( i );
		if ( !Q_strnicmp( pszWeaponAlias, partial, partialLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ numMatches++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", commandName, pszWeaponAlias );

			// Make sure we don't try to return too many place names
			if ( numMatches == COMMAND_COMPLETION_MAXITEMS )
				return numMatches;
		}
	}

	// search for melee weapons
	int index = g_MeleeWeaponInfoStore.GetFirstIndex();
	int iInvalidIndex = g_MeleeWeaponInfoStore.GetInvalidIndex();

	while ( index != iInvalidIndex )
	{
		CMeleeWeaponInfo *pInfo = g_MeleeWeaponInfoStore.GetMeleeWeaponByIndex( index );
		if ( pInfo )
		{
			const char *pszWeaponName = pInfo->GetWeaponName();
			if ( !Q_strnicmp( pszWeaponName, partial, partialLength ) )
			{
				// Add to the autocomplete array
				Q_snprintf( commands[ numMatches++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", commandName, pszWeaponName );

				// Make sure we don't try to return too many place names
				if ( numMatches == COMMAND_COMPLETION_MAXITEMS )
					return numMatches;
			}
		}

		index = g_MeleeWeaponInfoStore.GetNextIndex( index );
	}		
	
	// sort the commands so melee weapons don't always appear below the others
	qsort( commands, numMatches, COMMAND_COMPLETION_ITEM_LENGTH, StringSortFunc );

	return numMatches;
}


//--------------------------------------------------------------------------------------------------------
void Give( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( player && args.ArgC() >= 2 )
	{
		const char *arg = args[1];

		MDLCACHE_CRITICAL_SECTION();
		player->GiveNamedItem( arg, 0, false );
	}
}
static ConCommand give( "give", Give, "Give item to player.\n\tArguments: <item_name>", FCVAR_CHEAT, GiveAutocomplete );




//--------------------------------------------------------------------------------------------------------
class RemoveAllItems
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		for ( int i=0; i<WEAPON_MAX; ++i )
		{
			CTerrorWeapon *weapon = player->GetTerrorWeapon( (CSWeaponID)i );
			if ( weapon )
			{
				if ( i == WEAPON_PISTOL )
				{
					if ( weapon->IsDualWielding() )
					{
						CTerrorGun *gun = ToTerrorGun( weapon );
						if ( gun )
						{
							gun->RemoveSecondWeapon();
						}
					}
				}
				else
				{
					player->Weapon_Detach( weapon );
					UTIL_Remove( weapon );
				}
			}
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void RemoveItems( const CCommand &args )
{
	RemoveAllItems remove;
	ForEachSurvivor( remove );
}
static ConCommand z_removeitems("z_removeitems", RemoveItems, "Removes all items from survivors", FCVAR_CHEAT );


// we don't want to ship access to prototype upgrades
//--------------------------------------------------------------------------------------------------------
int UpgradeAddAutocomplete( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	char commandName[COMMAND_COMPLETION_ITEM_LENGTH];
	const char *firstSpace = V_strstr( partial, " " );
	if ( !firstSpace )
	{
		return 0;
	}

	int commandLength = firstSpace - partial;
	V_StrSlice( partial, 0, commandLength, commandName, sizeof( commandName ) );

	int numMatches = 0;
	partial += commandLength + 1;
	int partialLength = Q_strlen( partial );

	for( unsigned int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
	{
		const UpgradeInfo *info = GetUpgradeInfo( (SurvivorUpgradeType)i );
		if ( !info )
			continue;

		const char *upgradeStr = UpgradeToString( (SurvivorUpgradeType)i );
		if ( !Q_strnicmp( upgradeStr, partial, partialLength ) )
		{
			// Add to the autocomplete array
			Q_snprintf( commands[ numMatches++ ], COMMAND_COMPLETION_ITEM_LENGTH, "%s %s", commandName, upgradeStr );

			// Make sure we don't try to return too many place names
			if ( numMatches == COMMAND_COMPLETION_MAXITEMS )
				return numMatches;
		}
	}

	return numMatches;
}

//--------------------------------------------------------------------------------------------------------
void UpgradeAdd( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( !player )
		return;

	if ( !player->IsAlive() )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( args.ArgC() < 2 )
		return;

	SurvivorUpgradeType upgrade = StringToUpgrade( args[1] );
	if ( upgrade == UPGRADE_NONE )
	{
		UTIL_SayText( UTIL_VarArgs( "%s INVALID UPGRADE '%s'\n", player->GetPlayerName(), args[1] ), player );
	}
	else
	{
		player->AddUpgrade( upgrade );
	}
}
static ConCommand upgrade_add( "upgrade_add", UpgradeAdd, "Adds an upgrade to the survivor", FCVAR_CHEAT, UpgradeAddAutocomplete );


//--------------------------------------------------------------------------------------------------------
void UpgradeRemove( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( !player )
		return;

	if ( !player->IsAlive() )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( args.ArgC() < 2 )
		return;

	SurvivorUpgradeType upgrade = StringToUpgrade( args[1] );
	if ( upgrade == UPGRADE_NONE )
	{
		UTIL_SayText( UTIL_VarArgs( "%s INVALID UPGRADE '%s'\n", player->GetPlayerName(), args[1] ), player );
	}
	else
	{
		player->RemoveUpgrade( upgrade );
	}
}
static ConCommand upgrade_remove( "upgrade_remove", UpgradeRemove, "Removes an upgrade from the survivor", FCVAR_CHEAT, UpgradeAddAutocomplete );




//--------------------------------------------------------------------------------------------------------
// optimization for damage lookup, set by Spawn()
static int minigunBulletType = 0;

//-------------------------------------------------------------------------------------------------
// used to link player reports to a player
unsigned int CTerrorPlayer::m_sCurrentPlayerReportID = 0;

//-------------------------------------------------------------------------------------------------
// used to schedule post thinks
CUtlLinkedList<CTerrorPlayer *> g_TerrorPlayerPostThinkQueue;

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer::CTerrorPlayer() : m_music( this )
#if !defined(NO_STEAM)
	, m_CallbackGSClientAchievementStatusResponse( this, &CTerrorPlayer::OnGSClientAchievementStatusResponse )
#endif
{
	g_TerrorPlayerPostThinkQueue.AddToHead( this );
	m_flLastPostThink = -1.0f;
	m_bDoPostThink = true;
	m_flSpectatingKickTime = FLT_MAX;
	m_bIdleWhenTakingOverBot = false;

	// We need to do this here instead of in the CCSPlayer constructor because the new animstate
	// will do a ToTerrorPlayer() on our this pointer, which would fail in the CCSPlayer
	// constructor...
	m_PlayerAnimState = CreateTerrorPlayerAnimState( this );

	m_eyeVel = QAngle( 0, 0, 0 );
	m_eyeAccel = QAngle( 0, 0, 0 );
	m_eyePriorAngles = QAngle( 0, 0, 0 );
	m_eyeTimestamp = 0.0f;

	m_hasVisibleThreats = false;

	m_vomitStart = 0.0f;
	m_vomitFadeStart = 0.0f;

	m_bashedStart = 0.0f;

	m_salivaStart = 0.0f;

	m_lastTimeAlive = gpGlobals->curtime;
	m_lastIgnitionCause = DMG_BURN;

	m_isDoingRestoreNow = false;

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS+1; ++i )
	{
		memset( &m_currentStats[i], 0, sizeof( PZStatsType ) );
	}

	m_intensity.Reset();
	m_isCoughing = false;
	m_survivorKills = 0;
	m_checkpointSurvivorDamage = 0;
	m_missionSurvivorDamage = 0;
	m_tankTickets = 0;
	for( int classIndex = 0; classIndex < NUM_ZOMBIE_CLASSES; classIndex++ )
	{
		m_classSpawnCount.Set( classIndex, 0 );
	}

	m_score = 0;

	for( int t=0; t<MAX_NAV_TEAMS; ++t )
	{
		m_lastSpawnTime[t] = gpGlobals->curtime;
		m_hasSpawned[t] = false;
	}

	m_pEnteredArea = m_pLeftArea = NULL;
	m_vocalizer = new Vocalizer( this );

	SetClass( ZOMBIE_NORMAL );

	ResetClassSpawnSystem();	
	m_zombieClass = NUM_ZOMBIE_CLASSES;
	m_randomizedClass = (ZombieClassType)RandomInt( FIRST_SPECIAL_ZOMBIE, LAST_SPECIAL_ZOMBIE );
	m_survivorCharacter = INVALID_SURVIVOR_CHARACTER;
	m_isGhost = false;
	m_ghostOkForFinaleWave = false;
	m_isInMissionStartArea = false;

	m_deathPos = vec3_origin;
	m_timeOfDeath = 0.0f;	
	m_minDeadDuration = 99999.9f;
	m_maxDeadDuration = 0.0f;
	m_totalDeadDuration = 0.0f;
	m_deadCount = 0;
	m_farthestSurvivorFlowAtDeath = 0.0f;
	m_threatDot = 0.0f;

	m_shoveForce.Init();

	m_tongueOwner.Set( NULL );
	m_tongueVictim.Set( NULL );
	m_hasDonePullSounds = false;
	m_hasDoneStrainSounds = false;
	m_tongueVictimTimer.Invalidate();
	m_tankHintTimer.Invalidate();

	m_pounceScreamTimer.Invalidate();

	m_specialAttachTimer.Invalidate();
	m_fSpecialAttachTime = 0.0f;
	m_bSpecialFirmAttach = false;

	m_customAbility.Set( NULL );

	for( int typeIndex = 0; typeIndex < AWARD_TYPE_COUNT; typeIndex++ )
	{
		m_missionAwardCounts.Set( typeIndex, 0 );
	}

	for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
	{
		m_missionZombieKills.Set( typeIndex, 0 );
	}

	ResetCheckpointStats();

	m_missionIncaps = 0;
	m_missionDeaths = 0;
	m_missionAccuracy = 0;
	m_missionHeadshotAccuracy = 0;
	m_missionMedkitsUsed = 0;
	m_missionFirstAidShared = 0;
	m_missionPillsUsed = 0;
	m_missionMolotovsUsed = 0;
	m_missionPipebombsUsed = 0;
	m_missionBoomerBilesUsed = 0;
	m_missionAdrenalinesUsed = 0;
	m_missionDefibrillatorsUsed = 0;
	m_missionMeleeKills = 0;

	m_missionReviveOtherCount = 0;
	m_missionDamageTaken = 0;
	
	m_iLastPrimaryWeaponID = WEAPON_NONE;
	m_nLastPrimaryWeaponAmmo = 0;
	m_iLastSecondaryWeaponID = WEAPON_NONE;
	m_bLastHadElites = false;

	m_hRestoreSecondaryWeapon = NULL;

	m_cTeamSwitches = 0;

	m_spawnArea = NULL;

	m_grabArea = NULL;

	m_clientSettings = new KeyValues( "ClientSettings" );

	m_iNightVisionScale = 30; // PZs don't need it that bright, since we're playing with tonemapping on the client

	m_jockeyForwardMove = 0.0f;
	m_jockeySideMove = 0.0f;
	m_jockeyYaw = 0.0f;

	m_creditsIndex = 0;

	m_missionIDSpawnedOn = 0;
	m_teamSpawnedOn = 0;

	m_iBloodyHandsLevel = 0;

	m_activeSet.RemoveAll();

	m_populatedDeathEvent = NULL;

	m_missionStartMusicPlayed = false;

	m_bCommentaryStatueMode = false;

	g_nTerrorPlayers++;
	m_nPlayerIndex = g_nTerrorPlayers;

	m_flFlashLightResetTimer = 0.0f;
	m_bBeingRelocated = false;

	m_iPlayerReportID = 0;

	m_bIdleAfterLevelTransition = false;
	m_GoAFKTimer.Invalidate();

	m_bWasPresentAtSurvivalStart = false;
	m_flSurvivalRecordTime = 0.f;
	m_nSurvivalTopMedal = -1;

	m_iSpecialSlot = -1;

	m_bBeingRevivedByDefibrillator = false;

	m_flRideStartTime = 0.f;

	// Falling damage
	m_flTimeIgnoreFallDamage = 0.0f;
	m_bIgnoreFallDamageResetAfterImpact = false;

	// Ledge hang
	m_bEnableLedgeHang = true;
	
	m_fLastGnomeHealTime = -1.f;

	m_nGhostWarpTarget = SURVIVOR1;
	m_hBuildableButtonUseEnt.Set( NULL );

	m_iMutationSenseFlags = 0;
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer::~CTerrorPlayer()
{
	g_TerrorPlayerPostThinkQueue.FindAndRemove( this );

	m_clientSettings->deleteThis();
	delete m_vocalizer;

	if ( m_populatedDeathEvent )
	{
		m_populatedDeathEvent->deleteThis();
		m_populatedDeathEvent = NULL;
	}

	g_nTerrorPlayers--;
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::CreatePlayer( const char *className, edict_t *ed )
{
	CTerrorPlayer::s_PlayerEdict = ed;
	return (CTerrorPlayer*)CreateEntityByName( className );
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer* CTerrorPlayer::Instance( int iEnt )
{
	return ToTerrorPlayer( CBaseEntity::Instance( INDEXENT( iEnt ) ) );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity )
{
	if ( sv_turbophysics_shadow.GetBool() )
	{
		BaseClass::InitVCollision( vecAbsOrigin, vecAbsVelocity );
	}
	else
	{
		VPhysicsDestroyObject();
	}
}

				   
static ConVar sv_spectatoridletime( "sv_spectatoridletime", "3", FCVAR_CHEAT );
void CTerrorPlayer::MarkAsNotSpectating()
{
	// Kick time is sv_spectatoridletime minutes after all players spectate
	m_flSpectatingKickTime = gpGlobals->curtime + sv_spectatoridletime.GetFloat() * 60.0f;
}


//--------------------------------------------------------------------------------------------------------
void PrecachePlayerModelAndMaterials( CBaseAnimating *entity, const char *pathname, CUtlVector< const char * > *modelPaths )
{
	VPROF_BUDGET( "PrecachePlayerModelAndMaterials", "ZOMBIE" );

	Vector mins( -16, -16, -13 );
	Vector maxs( 16, 16, 75 );

	/*
	if ( !ZombieConsistency.GetBool() )
	{
		if ( modelPaths )
		{
			modelPaths->AddToTail( CloneString( pathname ) );
		}

		CBaseEntity::PrecacheModel( pathname );

		return;
	}
	*/

	//DevMsg( "Attempting to precache %s and its associated materials\n", pathname );
	entity->PrecacheModel( pathname );

	if ( IsX360() || filesystem->FileExists( pathname ) )
	{
		// TODO: the new consistency checking for materials can't CRC on the disk, because that can
		// be different than what got loaded into memory.  Figure out something for the cigarette
		// and the wallhack materials.  Skip the survivors for now...
		if ( modelPaths )
		{
			engine->ForceModelBounds( pathname, mins, maxs );
			entity->SetModel( pathname );
			CStudioHdr *hdr = entity->GetModelPtr();
			if ( hdr )
			{
				const studiohdr_t * studio = hdr->GetRenderHdr();
				if ( studio )
				{
					if ( modelPaths )
					{
						modelPaths->AddToTail( CloneString( pathname ) );
					}

					// Check each texture.  The model contains a list of texture directories and a list of
					// texture filenames.  We have to concatenate them and see which directory is used for
					// each texture.  Odd, but it's a limitation of the model format.
					for ( int i=0; i<studio->numtextures; ++i )
					{
						mstudiotexture_t *texture = studio->pTexture( i );

						KeyValues *vmt = new KeyValues( "vmt" );
						for ( int dir=0; dir<studio->numcdtextures; ++dir )
						{
							CFmtStrN< MAX_PATH > buffer;
							buffer.sprintf( "materials/%s%s.vmt", studio->pCdtexture( dir ), texture->pszName() );
							if ( !filesystem->FileExists( buffer ) )
							{
								continue; // try the next dir/filename variant
							}

							//Msg( "Forcing simple material %s\n", buffer.Access() );
							engine->ForceSimpleMaterial( buffer );
							break;
						}
						vmt->deleteThis();
					}
				}
			}
		}
	}
	else
	{
		Warning( "Couldn't precache %s\n", pathname );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Precache( void )
{
	VPROF_BUDGET( "CTerrorPlayer::Precache", "ZOMBIE" );

	// If our max health is nonzero, we've already started spawning in once.  Precaching is moot now.
	if ( m_iMaxHealth != 0 )
	{
		BaseClass::Precache();
		return;
	}

	// Remove old player model string names
	for ( int type=0; type<NUM_ZOMBIE_CLASSES; ++type )
	{
		for ( int i=0; i<InfectedModels[type].Count(); ++i )
		{
			delete[] InfectedModels[type][i];
		}
		InfectedModels[type].RemoveAll();
	}

	PrecacheSurvivorModels();

	PrecacheModel( "models/infected/limbs/exploded_boomer.mdl" );
	PrecacheModel( "models/infected/limbs/exploded_boomer_head.mdl" );
	PrecacheModel( "models/infected/limbs/exploded_boomer_rarm.mdl" );
	PrecacheModel( "models/infected/limbs/exploded_boomer_steak1.mdl" );
	PrecacheModel( "models/infected/limbs/exploded_boomer_steak2.mdl" );
	PrecacheModel( "models/infected/limbs/exploded_boomer_steak3.mdl" );

	// The Boomette has different gibs
	KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo();
	if ( pMissionInfo && !pMissionInfo->GetBool( "no_female_boomers" ) )
	{
		PrecacheModel( "models/infected/limbs/exploded_boomette.mdl" );
		PrecachePlayerModelAndMaterials( this, "models/infected/boomette.mdl", &InfectedModels[ ZOMBIE_BOOMER ] );
	}

	PrecacheModel( "models/infected/smoker_tongue_attach.mdl" );
	PrecacheModel( "models/w_models/weapons/w_eq_defibrillator_no_paddles.mdl" );

	if ( IsX360() || engine->IsCreatingXboxReslist() || engine->IsDedicatedServerForXbox() )
	{
		KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo();
		if ( pMissionInfo->GetBool( "allow_diesel", false ) )
		{
			PrecacheModel( "models/props_junk/dieselcan.mdl" );
		}
	}
	else
	{
		PrecacheModel( "models/props_junk/dieselcan.mdl" );
	}

	// Find infected player models
	PrecachePlayerModelAndMaterials( this, "models/infected/hunter.mdl", &InfectedModels[ ZOMBIE_HUNTER ] );
	PrecachePlayerModelAndMaterials( this, "models/infected/smoker.mdl", &InfectedModels[ ZOMBIE_SMOKER ] );
	PrecachePlayerModelAndMaterials( this, "models/infected/boomer.mdl", &InfectedModels[ ZOMBIE_BOOMER ] );
	
	if ( !IsExternalArtBuild() )
	{
		PrecachePlayerModelAndMaterials( this, "models/infected/spitter.mdl", &InfectedModels[ ZOMBIE_SPITTER ] );
		PrecachePlayerModelAndMaterials( this, "models/infected/jockey.mdl", &InfectedModels[ ZOMBIE_JOCKEY ] ); 
		PrecachePlayerModelAndMaterials( this, "models/infected/charger.mdl", &InfectedModels[ ZOMBIE_CHARGER ] );
	}

	// Brock H. - TRS - 07/12/2010
	// Checks the mission.txt file for a tank model variant for the current map / game mode
	// Returns true if there is a variant, otherwise false. 
	const char *szTankModel = "models/infected/hulk.mdl";
	if ( KeyValues *pMap = CTerrorGameRules::GetMissionCurrentMap() )
	{
		const char * szTankVariant = pMap->GetString( "TankVariant", "" );
		if ( szTankVariant && szTankVariant[0] )
		{
			szTankModel = szTankVariant;
		}
	}

	PrecachePlayerModelAndMaterials( this, szTankModel, &InfectedModels[ ZOMBIE_TANK ] );

	PrecacheMaterial( "particle/particle_smokegrenade" );

	BaseClass::Precache();

	PrecacheScriptSound( "Player.JumpLand" );
	PrecacheScriptSound( "PlayerZombie.JumpLand" );

	// PrecacheScriptSound( "Player.FleshRip" );
	PrecacheScriptSound( "Player.HitInternal" );
	PrecacheScriptSound( "Player.Heartbeat" );
	PrecacheScriptSound( "Player.Fall" );
	PrecacheScriptSound( "Player.BandagingWounds" );
	PrecacheScriptSound( "Player.AwardUpgrade" );

	PrecacheScriptSound( "Player.NeckSnap" );

	PrecacheScriptSound( "Blood.Splat" );
	//PrecacheScriptSound( "Vomit.Hit" );
	PrecacheScriptSound( "Vomit.Use" );

	PrecacheScriptSound( "Player.UsingGasCan");
	PrecacheScriptSound( "Player.UsingGasCanStop");

	PrecacheScriptSound( "SmokerZombie.Pain" );
	PrecacheScriptSound( "SmokerZombie.PainShort" );
//	PrecacheScriptSound( "SmokerZombie.Howl" );
	PrecacheScriptSound( "SmokerZombie.Alert" );
	PrecacheScriptSound( "SmokerZombie.Warn" );
	PrecacheScriptSound( "SmokerZombie.TongueAttack" );
	PrecacheScriptSound( "SmokerZombie.TongueHit" );
	PrecacheScriptSound( "SmokerZombie.TongueRetract" );
	PrecacheScriptSound( "SmokerZombie.TongueFly" );
	PrecacheScriptSound( "Player.Choke" );

	PrecacheScriptSound( "HulkZombie.Thud" );
	PrecacheScriptSound( "HulkZombie.Pain" );
	PrecacheScriptSound( "HulkZombie.PainFire" );

	PrecacheScriptSound( "PlayerZombie.BecomeGhost" );
	PrecacheScriptSound( "PlayerZombie.BecomeReal" );
	PrecacheScriptSound( "PlayerZombie.Rage" );
	PrecacheScriptSound( "PlayerZombie.Breathe" );	
	PrecacheScriptSound( "PlayerZombie.Attack" );
	PrecacheScriptSound( "PlayerZombie.AttackMiss" );
	PrecacheScriptSound( "PlayerZombie.AttackHit" );
	PrecacheScriptSound( "PlayerZombie.Hurt" );
	PrecacheScriptSound( "PlayerZombie.Die" );
	PrecacheScriptSound( "PlayerZombie.CullWarn" );
	PrecacheScriptSound( "PlayerZombie.Fall" );
	PrecacheScriptSound( "PlayerZombie.Thud" );

	PrecacheScriptSound( "HunterZombie.LungeLand" );
	PrecacheScriptSound( "HunterZombie.Pounce" );
	PrecacheScriptSound( "HunterZombie.Lunge" );
	PrecacheScriptSound( "HunterZombie.Pounce.Cancel" );
	PrecacheScriptSound( "HunterZombie.Pounce.Hit" );
	PrecacheScriptSound( "HunterZombie.Pounce.FlyLoop" );
	PrecacheScriptSound( "HunterZombie.Pounce.Miss" );
	PrecacheScriptSound( "HunterZombie.Growl" );
	PrecacheScriptSound( "HunterZombie.Warn" );
	PrecacheScriptSound( "HunterZombie.Alert" );
	PrecacheScriptSound( "HunterZombie.Pounce.shred" );
	PrecacheScriptSound( "HunterZombie.Death" );
	PrecacheScriptSound( "HunterZombie.Pain" );
	PrecacheScriptSound( "HunterZombie.PainShort" );

	PrecacheScriptSound( "BoomerZombie.Alert" );
	PrecacheScriptSound( "BoomerZombie.Pain" );
	PrecacheScriptSound( "BoomerZombie.PainShort" );

	PrecacheScriptSound( "JockeyZombie.Ride" );

	PrecacheScriptSound( "Hint.Critical" );
	PrecacheScriptSound( "Hint.Helpful" );
	PrecacheScriptSound( "Hint.LittleReward" );
	PrecacheScriptSound( "Hint.BigReward" );

	PrecacheScriptSound( "Instructor.LessonStart" );
	PrecacheScriptSound( "Instructor.ImportantLessonStart" );

	PrecacheScriptSound( "Scavenge.point_scored" );
	PrecacheScriptSound( "Scavenge.zero_time" );
	PrecacheScriptSound( "ScavengeSB.ZeroScore" );
	PrecacheScriptSound( "ScavengeSB.OpenTiePanel" );
	PrecacheScriptSound( "ScavengeSB.DisplayChange" );
	PrecacheScriptSound( "ScavengeSB.RoundScoreIncrement" );
	PrecacheScriptSound( "ScavengeSB.MatchScoreIncrement" );
	PrecacheScriptSound( "ScavengeSB.RoundTimeIncrement" );
	PrecacheScriptSound( "ScavengeSB.MatchScoreFinal" );
	PrecacheScriptSound( "Scavenge.ClusterSpawned" );

	PrecacheScriptSound( "Weapon.Swing" );
	PrecacheScriptSound( "Weapon.HitSurvivor" );
	PrecacheScriptSound( "Weapon.HitWorld" );
	PrecacheScriptSound( "Weapon.HitBoomer" );
	PrecacheScriptSound( "Weapon.HitInfected" );
	PrecacheScriptSound( "Weapon.HitClown" );

	PrecacheScriptSound( "Knife.StabHunter" );
	PrecacheScriptSound( "Knife.BreakTongue" );
	PrecacheScriptSound( "BlindingFlash" );

	PrecacheScriptSound( "ChargerZombie.Smash" );

	PrecacheScriptSound( "Player.LaserOn" );

	CBaseEntity::PrecacheScriptSound( "Event.NewAvailableZombie" );

	PrecacheParticleSystem( "water_trail_directional" );
	PrecacheParticleSystem( "water_trail_directional_walk" );
	PrecacheParticleSystem( "water_trail_idle" );
	PrecacheParticleSystem( "burning_character" );
	PrecacheParticleSystem( "burning_character_screen" );
	PrecacheParticleSystem( "speech_voice" );
	PrecacheParticleSystem( "water_splash" );
	PrecacheParticleSystem( "cigarette_smoke" );
	PrecacheParticleSystem( "smoker_spore_trail" );
	PrecacheParticleSystem( "smoker_smokecloud" );
	PrecacheParticleSystem( "smoker_smokecloud_camera" );
	PrecacheParticleSystem( "boomer_vomit_screeneffect" );
	PrecacheParticleSystem( "smoker_screen_effect" );
	PrecacheParticleSystem( "spitter_slime_trail" );

	PrecacheResponseSystem();
}

//--------------------------------------------------------------------------------------------------------
// Precache the L4D1 survivors based on the population script
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PrecacheSurvivorModels( void )
{
	VPROF_BUDGET( "PrecacheSurvivorModels", "SURVIVOR" );

	// Assume L4D2 survivor player models (0-3)
	int iFirstSurvivor = FIRST_L4D2_SURVIVOR;
	int iNumSurvivors = NUM_SURVIVOR_CHARACTERS;

	if ( CTerrorGameRules::GetSurvivorSet() == L4D1_SURVIVORS )
	{
		// Precache L4D1 survivor player models instead (4-7)
		iFirstSurvivor = FIRST_L4D1_SURVIVOR;
		iNumSurvivors = NUM_SURVIVOR_CHARACTERS_INCL_L4D1;
	}

	if ( precache_all_survivors.GetBool() )
	{
		iFirstSurvivor = FIRST_L4D2_SURVIVOR;
		iNumSurvivors = NUM_SURVIVOR_CHARACTERS_INCL_L4D1;
	}

	for ( int i = iFirstSurvivor; i < iNumSurvivors; ++i )
	{
		const char *playerModelName = SurvivorModels[i];
		PrecachePlayerModelAndMaterials( this, playerModelName, NULL );
	}

	// Let the population script precache individual survivor characters
	ZombiePopulation.Revert();
	TheNavMesh->GetPlacesFromNavFile( NULL );	
	KeyValues *pPopulationData = TheDirector->GetPopulationData();
	if ( !pPopulationData )
		return;

	KeyValues *areaPopulation = pPopulationData->FindKey( ZombiePopulation.GetString(), false );
	if ( !areaPopulation  )
		return;

	const char *survivorPrefix = "survivor";
	KeyValues *modelKey = areaPopulation->GetFirstSubKey();
	while ( modelKey )
	{
		const char *modelBaseName = modelKey->GetName();
		if ( Q_strnicmp( modelBaseName, survivorPrefix, strlen( survivorPrefix ) ) != 0 )
		{
			modelKey = modelKey->GetNextKey();
			continue;
		}

		CFmtStr targetModelName( "models/survivors/%s.mdl", modelBaseName );
		PrecachePlayerModelAndMaterials( this, targetModelName.Access(), NULL );

		modelKey = modelKey->GetNextKey();
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	auto original = [&]() -> void
	{
	VPROF_BUDGET( "CTerrorPlayer::PlayerRunCommand", "ZombieExpensive" );

	extern ConVar bot_mimic;
	extern ConVar bot_mimic_yaw_offset;
	int iMimic = abs( bot_mimic.GetInt() );
	if ( iMimic <= gpGlobals->maxClients && iMimic != entindex() )
	{
		CBasePlayer *mimickedPlayer = UTIL_PlayerByIndex( iMimic );
		if ( mimickedPlayer )
		{
			if ( mimickedPlayer->GetLastUserCommand() )
			{
				// if we've selected a specific bot, just mimic it - otherwise mimic all
				if ( !TheNextBots().GetSelected() || TheNextBots().GetSelected()->IsSelf( this ) )
				{
					*ucmd = *mimickedPlayer->GetLastUserCommand();
					ucmd->viewangles[YAW] += bot_mimic_yaw_offset.GetFloat();

					if ( ucmd->weaponselect != 0 )
					{
						CTerrorWeapon *weapon = assert_cast< CTerrorWeapon * >( CBaseEntity::Instance( ucmd->weaponselect ) );
						if ( weapon )
						{
							CBaseCombatWeapon *botWeapon = Weapon_GetSlot( weapon->GetSlot() );
							if ( botWeapon )
							{
								ucmd->weaponselect = botWeapon->entindex();
							}
							else
							{
								ucmd->weaponselect = 0;
							}
						}
					}

					if ( mimickedPlayer->FlashlightIsOn() && !FlashlightIsOn() )
					{
						FlashlightTurnOn( true );
					}
					else if ( !mimickedPlayer->FlashlightIsOn() && FlashlightIsOn() )
					{
						FlashlightTurnOff( true );
					}

					pl.fixangle = FIXANGLE_NONE;
				}
			}
		}
	}

	// incapacitated survivors can't do much of anything
	if ( IsIncapacitated() )
	{
		if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			ucmd->buttons &= ~IN_ATTACK;
		}

		if ( ucmd->buttons & IN_ATTACK )
		{
			OnIncapacitatedAttack();
		}

		ucmd->sidemove = ucmd->upmove = 0;
		if ( IsHangingFromLedge() && m_canLetGoOfLedge )
		{
			ucmd->buttons &= ~(IN_FORWARD|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2);// clear movement, except for jump
		}
		else
		{
			ucmd->buttons &= ~(IN_JUMP|IN_BACK|IN_USE|IN_MOVELEFT|IN_MOVERIGHT|IN_ATTACK2);// clear movement
			if ( !CanCrawl() )
			{
				ucmd->buttons &= ~(IN_FORWARD);// clear forward movement
				ucmd->forwardmove = 0;
			}
		}
	}

	if ( IsUsingMountedWeapon() && (ucmd->buttons & (IN_JUMP|IN_FORWARD|IN_BACK|IN_MOVELEFT|IN_MOVERIGHT|IN_USE|IN_ATTACK2)) != 0 )
	{
		const float DisengageDelay = 1.0f;
		if ( m_useEntityTimer.GetElapsedTime() > DisengageDelay )
		{
			ClearUseEntity();
		}
	}

	bool wasOnLadder = GetMoveType() == MOVETYPE_LADDER;

	BaseClass::PlayerRunCommand( ucmd, moveHelper );

	bool isOnLadder = GetMoveType() == MOVETYPE_LADDER;
	if ( isOnLadder && !wasOnLadder )
	{
		OnLadderMount();
	}
	else if ( !isOnLadder && wasOnLadder )
	{
		OnLadderDismount();
	}
	};
	CBaseEntity *pPlayer = this;
	g_ServerGamePoints.m_Entities.m_PlayerRunCmd.Invoke( original, pPlayer, ucmd );
}


//-------------------------------------------------------------------------------------------------
/**
 * Collect new active area set 
 */
class CollectActiveAreas
{
public:
	CollectActiveAreas( CTerrorPlayer *me )
	{
		m_me = me;
		m_Areas.EnsureCapacity( 256 );
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_STOP_SCAN ) )
		{
			return false;
		}

		// if this area is behind an enabled zombie border, skip it
		if ( CZombieBorder::IsBehindZombieBorder( area->GetCenter() ) )
			return true;

		if ( !area->IsTerrorMarked() )
		{
			// use each area only once per scan
			area->TerrorMark();
			m_Areas.AddToTail( area );
		}

		return true;
	}

	void ProcessFoundAreas()
	{
		int nCount = m_Areas.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			TerrorNavArea *area = m_Areas[i];
			if ( !area->IsInActiveSet( m_me->GetCharacter() ) )
			{
				m_me->AddToActiveSet( area );

				if ( developer.GetInt() > 2 )
				{
					DevMsg( "%s: area %d entered AAS\n", m_me->GetPlayerName(), area->GetID() );
				}
			}
		}
	}

	CTerrorPlayer *m_me;
	CUtlVector< TerrorNavArea * > m_Areas;
};


//--------------------------------------------------------------------------------------------------------
class ClearVisibility
{
public:
	ClearVisibility( CTerrorPlayer *who )
	{
		m_who = who;
	}

	bool operator() ( TerrorNavArea *area )
	{
		//bool wasVisible = area->IsPotentiallyVisibleToSurvivorTeam();

		area->ClearSurvivorPotentialVisibility( m_who->GetCharacter() );
		area->ClearSurvivorCompleteVisibility( m_who->GetCharacter() );


		/*
		if ( wasVisible && !area->IsPotentiallyVisibleToSurvivorTeam() )
		{
			// just left survivor team's sight - start cleared timer
			area->MarkAreaCleared( m_who );
		}
		*/

		return true;
	}

	CTerrorPlayer *m_who;
};


//--------------------------------------------------------------------------------------------------------
class SetVisibility
{
public:
	SetVisibility( CTerrorPlayer *who, TerrorNavArea *sourceArea )
	{
		m_who = who;
		m_sourceArea = sourceArea;
		m_exposedArea = 0.0f;

	}

	bool operator() ( TerrorNavArea *area )
	{
		area->MarkAsPotentiallyVisibileToSurvivor( m_who->GetCharacter() );

		if ( m_sourceArea->IsCompletelyVisible( area ) )
		{
			area->MarkAsCompletelyVisibileToSurvivor( m_who->GetCharacter() );

			// track the geometric area that has been newly exposed in the AAS
			if ( !area->IsCleared( m_who ) )
			{
				// wasn't previously cleared, now it will be
				m_exposedArea += area->GetSizeX() * area->GetSizeY();
			}

			// mark cleared - if Survivor stays in this area too long, timer might expire
			area->MarkAreaCleared( m_who );
		}

		return true;
	}

	CTerrorPlayer *m_who;
	TerrorNavArea *m_sourceArea;
	float m_exposedArea;
};


//--------------------------------------------------------------------------------------------------------
/**
 * We have moved into a new nav area
 */
void CTerrorPlayer::OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea )
{
	VPROF_BUDGET( "CTerrorPlayer::OnNavAreaChanged", "CTerrorPlayer::OnNavAreaChanged" );

	if ( developer.GetInt() > 2 )
	{
		if ( enteredArea )
		{
			DevMsg( "%s entered nav area %d\n", GetPlayerName(), enteredArea->GetID() );
		}
		else
		{
			DevMsg( "%s left the nav mesh\n", GetPlayerName() );
		}
	}

	// note when we entered this area
	m_enteredNavAreaTimer.Start();
	m_exposedArea = 0.0f;

	// Update our no flashlight award
	if ( enteredArea && IsAlive() && GetTeamNumber() == TEAM_SURVIVOR )
	{
		if ( !m_hasUsedFlashlight && FlashlightIsOn() )
		{
			TerrorNavArea *area = dynamic_cast< TerrorNavArea * >(enteredArea);
			if ( area && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
			{
				AWARD_LOG(2, UTIL_VarArgs("%s(%d) -DarkMission- Left safety with flashlight on.\n", GetPlayerName(), GetUserID()) );
				m_hasUsedFlashlight = true;
			}
		}
	}

	if ( survivor_lazy_active_set.GetBool() )
	{
		m_pEnteredArea = enteredArea;
		if ( !m_pLeftArea )
		{
			m_pLeftArea = leftArea;
		}
	}
	else
	{
		UpdateActiveSet(enteredArea, leftArea);
	}

	// tell the Director
	VProfCode( TheDirector->OnPlayerNavAreaChanged( this, enteredArea, leftArea ) );

	VProfCode( m_vocalizer->OnNavAreaChanged( enteredArea, leftArea ) );

	VProfCode( BaseClass::OnNavAreaChanged( enteredArea, leftArea ) );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnNavAreaRemoved( CNavArea *removedArea )
{
	BaseClass::OnNavAreaRemoved( removedArea );

	if ( m_pEnteredArea == removedArea || m_pLeftArea == removedArea )
	{
		m_pEnteredArea = m_pLeftArea = NULL;
	}

	if ( m_activeSet.FindAndRemove( removedArea ) )
	{
		if ( nav_edit.GetBool() )
		{
			DevMsg( "Removed area %d from %s's active area set\n", removedArea->GetID(), GetPlayerName() );
		}
	}

	if ( m_spawnArea == removedArea )
	{
		m_spawnArea = NULL;
	}

	if ( m_grabArea == removedArea )
	{
		m_grabArea = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InitialSpawn( void )
{
	// Skip CCSPlayer::InitialSpawn() - that goes into STATE_WELCOME, which spawns us, etc.
	CBasePlayer::InitialSpawn();

	if ( WantsMOTD() )
	{
		if ( CommandLine()->FindParm( "-makereslists" ) ) // don't show the MOTD when making reslists
		{
			engine->ClientCommand( edict(), "jointeam 3\n" );
		}
		else
		{
			ShowMOTD();
		}
	}

}



//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps )
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( IsGhost() )
			return false;

		requiredCaps |= FCAP_USEABLE_BY_INFECTED; 
		return BaseClass::IsUseableEntity( pEntity, requiredCaps );
	}

	if ( !IsAlive() )
		return false;

	// HACK: If this entity has a script use handler installed, always use it
	// no matter what the object caps say.
	if ( pEntity->m_hScriptUseTarget )
		return true;

	return CBasePlayer::IsUseableEntity( pEntity, requiredCaps );
}

class UnusedSurvivorCharacter
{
public:
	UnusedSurvivorCharacter( const CBasePlayer *pIgnore, int iTeam )
	{
		m_pIgnore = pIgnore;
		m_iTeam = iTeam;

		SurvivorCharacterType character = ( m_iTeam == TEAM_SURVIVOR ) ? FIRST_L4D2_SURVIVOR : FIRST_L4D1_SURVIVOR;
		for ( int i=0; i< NUM_SURVIVOR_CHARACTERS; i++ )
		{
			m_unusedCharacters.AddToTail( (SurvivorCharacterType)( character+i ) );
		}

		for ( int i=m_unusedCharacters.Count()-1; i>=0; --i )
		{
			if ( m_iTeam == TEAM_SURVIVOR && IsCharacterUsedByTransitioningPlayer( m_unusedCharacters[i] ) )
			{
				m_unusedCharacters.Remove( i );
			}
		}
	}

	bool operator()( CBasePlayer *player )
	{
		if ( m_pIgnore == player )
			return true;

		if ( m_iTeam != player->GetTeamNumber() )
			return true;

		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( player );
		if ( !pTerrorPlayer )
			return true;

		m_unusedCharacters.FindAndRemove( pTerrorPlayer->GetCharacter() );

		return true;
	}

	bool IsCharacterAvailable( SurvivorCharacterType character )
	{
		return ( m_unusedCharacters.Find( character ) != m_unusedCharacters.InvalidIndex() );
	}

	const CBasePlayer *m_pIgnore;
	CUtlVector< SurvivorCharacterType > m_unusedCharacters;
	int m_iTeam;
};


//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType CTerrorPlayer::ChooseSurvivorCharacter( SurvivorCharacterType character ) const
{
	Assert( IsOnASurvivorTeam() );

	int iTeam = GetTeamNumber();

	if ( character < FIRST_L4D2_SURVIVOR || character >= NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
		character = INVALID_SURVIVOR_CHARACTER;

	if ( character == INVALID_SURVIVOR_CHARACTER )
	{
		character = m_desiredCharacter;
	}

	UnusedSurvivorCharacter unusedCharacters( this, iTeam );
	ForEachPlayer( unusedCharacters );

	CUtlVector< SurvivorCharacterType > *characters = &unusedCharacters.m_unusedCharacters;
	if ( character != INVALID_SURVIVOR_CHARACTER && unusedCharacters.IsCharacterAvailable( character ) )
	{
		// just use that one
		return character;
	}

	if ( characters->Count() > 0 )
	{
		return characters->Element( RandomInt( 0, characters->Count() - 1 ) );
	}
	else
	{
		Assert( 0 );	

		// Character is not available, all are in use, so something is wrong. Give them a random valid one
		return (SurvivorCharacterType)( ( iTeam == TEAM_SURVIVOR ) ? RandomInt( SURVIVOR1, SURVIVOR4 ) : RandomInt( SURVIVOR5, SURVIVOR8 ) );						
	}
}


//--------------------------------------------------------------------------------------------------------
class FindCharacter
{
	SurvivorCharacterType m_character;
	CTerrorPlayer *m_player;

public:
	FindCharacter( SurvivorCharacterType character )
	{
		m_character = character;
		m_player = NULL;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( !player->IsOnASurvivorTeam() )
			return true;

		if ( player->GetCharacter() == m_character )
		{
			m_player = player;
			return false; // stop early
		}

		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_player;
	}
};


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType character )
{
	// if invalid character, bail immediately.
	if ( character == INVALID_SURVIVOR_CHARACTER )
		return NULL;

	FindCharacter find( ConvertToInternalCharacter( character ) );
	ForEachTerrorPlayer( find );
	return find.GetPlayer();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnClientSettingsChanged( void )
{
	// Update our cached FCVAR_USERINFO vars

	struct ClientSettings_t {
		const char *cvarName;
		const char *botValue;
	};
	
	ClientSettings_t vars[] =
	{
		{ "fov_desired", "90" },
		{ "voice_spatialize", "0" },
	};

	MEM_ALLOC_CREDIT();
	for ( int i=0; i<ARRAYSIZE(vars); ++i )
	{
		const char *varName = vars[i].cvarName;
		const char *botValue = vars[i].botValue;
		if ( IsBot() && botValue && *botValue )
		{
			m_clientSettings->SetString( varName, botValue );
		}
		else
		{
			const char *valueStr = engine->GetClientConVarValue( entindex(), varName );
			if ( valueStr )
			{
				m_clientSettings->SetString( varName, valueStr );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Finds a character name for survivors based on the model name
 */
SurvivorCharacterType GetCharacterFromModel( const char *modelPath )
{
	char character[64] = "";

	if ( modelPath )
	{
		const char *prefix = "models/survivors/survivor_";
		if ( Q_strncmp( modelPath, prefix, Q_strlen( prefix ) ) == 0 )
		{
			Q_StrSlice( modelPath, Q_strlen( prefix ), -4, character, sizeof( character ) );

			// Model is still TeenAngst, but we want to switch off of TeenGirl.
			if ( FStrEq( character, "TeenAngst" ) )
			{
				V_strncpy( character, "TeenGirl", sizeof( character ) );
			}
		}
		else
		{
			V_snprintf( character, sizeof( character ), "invalid" );
		}
	}
	else
	{
		V_snprintf( character, sizeof( character ), "invalid" );
	}

	return GetCharacterFromName( character );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetModelFromClass( void )
{
	MDLCACHE_CRITICAL_SECTION();

	if ( IsOnASurvivorTeam() )
	{
		// Don't choose a new model if we're already a survivor model
		bool modelChosen = false;
		const char *modelName = STRING( GetModelName() );
		if ( !modelName )
			modelName = "";
		for ( int i=0; i<SurvivorModels.Count(); ++i )
		{
			if ( FStrEq( SurvivorModels[i], modelName ) )
			{
				modelChosen = true;
				break;
			}
		}

		SurvivorCharacterType character = m_survivorCharacter;

		if ( !modelChosen )
		{
			// Choose a new model
			character = ChooseSurvivorCharacter( character );
			m_iClass = (int)character + FIRST_T_CLASS;
			const char *pszModelName = GetSurvivorModelName( character );
			UTIL_LogPrintf( "SetModelFromClass: Survivor %s changed model from %s to %s via SetModelFromClass\n",
				GetPlayerName(), STRING( GetModelName() ), pszModelName );
			SetModel( pszModelName );
		}

		// set the color based on the model
		m_nRenderMode = kRenderTransColor;
		m_nRenderFX = kRenderFxNone;
		SetRenderColor( 255, 255, 255 );
		SetRenderAlpha( 255 );
		m_nSkin = 0;

		// spawning as a survivor clears our survivor kill count
		m_survivorKills = 0;
		for( int classIndex = 0; classIndex < NUM_ZOMBIE_CLASSES; classIndex++ )
		{
			m_classSpawnCount.Set( classIndex, 0 );
		}

		SetCharacter( character );
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE && GetClass() == ZOMBIE_NORMAL )
	{
		Assert( false );
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		ZombieClassType zombieClass = GetClass();
		if ( zombieClass == NUM_ZOMBIE_CLASSES )	// bots being added to the server are of type NUM_ZOMBIE_CLASSES
		{
			zombieClass = ZOMBIE_NORMAL;
		}
		CUtlVector< const char * > *models = &InfectedModels[zombieClass];
		if ( !models->Count() )
		{
			models = &InfectedModels[ ZOMBIE_HUNTER ];
		}
		
		int index = RandomInt( 0, models->Count() - 1 );
		
		// Allow for the Boomette
		if ( zombieClass == ZOMBIE_BOOMER )
		{	
			// assume the male boomer
			index = 0;

			// Respect any mission-wide restrictions on a female boomer
			KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo();
			if ( pMissionInfo && !pMissionInfo->GetBool( "no_female_boomers" ) )
			{
				// If we're replacing an existing zombie, then use the same gender
				if ( g_ZombieReplacementGender == GENDER_MALE )
				{
					index = 0;	// Always the normal Boomer
				}
				else if ( g_ZombieReplacementGender == GENDER_FEMALE )
				{
					index = 1;	// Boomette is always the second model of the type
				}
				else
				{
					if ( ( RandomInt( 1, 100 ) <= z_female_boomer_spawn_chance.GetFloat() ) )
					{
						index = 1;
					}
				}
			}
		}

		SetModel( (*models)[index] );

		CStudioHdr *pHdr = GetModelPtr();
		if ( pHdr )
		{
			m_nSkin = RandomInt( 0, pHdr->numskinfamilies()-1 );
		}
	}
	else
	{
		SetModel( InfectedModels[ ZOMBIE_HUNTER ][0] );

		CStudioHdr *pHdr = GetModelPtr();
		if ( pHdr )
		{
			m_nSkin = RandomInt( 0, pHdr->numskinfamilies()-1 );
		}
	}

	CUtlVector< const char * > groups;

	groups.AddToTail( "Head" );
	RandomizeBodygroups( groups );

	groups.RemoveAll();
	groups.AddToTail( "UpperBody" );
	RandomizeBodygroups( groups );

	groups.RemoveAll();
	groups.AddToTail( "LowerBody" );
	RandomizeBodygroups( groups );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetModelFromClassAtSpawn( void )
{
	if ( IsOnASurvivorTeam() )
	{
		SetModelFromClass();	// Zombies set their model at the end of SetZombieClass, which is after BaseClass:Spawn since SetClass also does hitpoints, which BaseEntity::Spawn would overwrite.
	}
}

//--------------------------------------------------------------------------------------------------------
const char *CTerrorPlayer::GetSurvivorModelName( SurvivorCharacterType character )
{
	if ( character >= FIRST_L4D1_SURVIVOR && character < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
	{
		const char *pszCharacterName = SurvivorCharacterName( character );

		if ( !Q_strcmp( pszCharacterName, "TeenGirl" ) )
		{
			pszCharacterName = "TeenAngst";
		}

		CFmtStr str;
		str.sprintf( "survivor_%s_light", pszCharacterName );

		// make sure the population thinks this model should be loaded. If the '_light' version exists,
		// then use that one.

		KeyValues *pPopulationData = TheDirector->GetPopulationData();
		if ( pPopulationData )
		{
			KeyValues *areaPopulation = pPopulationData->FindKey( ZombiePopulation.GetString(), false );
			if ( areaPopulation  )
			{
				KeyValues *modelKey = areaPopulation->GetFirstSubKey();
				while ( modelKey )
				{
					const char *modelBaseName = modelKey->GetName();
					if ( !Q_strnicmp( modelBaseName, str, Q_strlen( str ) ) )
					{
						return SurvivorModelsLight[(int)character];
					}

					modelKey = modelKey->GetNextKey();
				}
			}
		}
	}

	int iSurvivor = ConvertToExternalCharacter( character );
	return SurvivorModels[ iSurvivor ];
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::GetIntoGame( void )
{
	CTerrorGameRules *MPRules = TerrorGameRules();
	if ( IsOnASurvivorTeam() && m_desiredCharacter != INVALID_SURVIVOR_CHARACTER && MPRules->FPlayerCanRespawn( this ) )
	{
		SurvivorCharacterType character = ChooseSurvivorCharacter( m_desiredCharacter );
		m_iClass = (int)character + FIRST_T_CLASS;
		const char *pszModelName = GetSurvivorModelName( character );
		UTIL_LogPrintf( "(SKIN) Survivor %s changed model from %s to %s via GetIntoGame\n",
			GetPlayerName(), STRING( GetModelName() ), pszModelName );
		SetModel( pszModelName );
		SetCharacter( character );
	}

	bool alive = BaseClass::GetIntoGame();
	if ( alive )
	{
		if ( GetTeamNumber() == TEAM_SURVIVOR )
		{
			// A survivor only ever spawns at full health if he is at a PlayerStart zone.  Otherwise he is either making a map
			// transition and PlayerChangeLevel will overwrite this again with the proper value, OR he is hopping in and out of the
			// server like a cheater to get healed to 100.
			if ( m_spawnArea && !m_spawnArea->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) )
			{
				// Spawn sets us to 100 in CBasePlayer::SharedSpawn, and m_iMaxHealth is set to m_iHealth in CBasePlayer::Spawn.  
				// So we can do this now, after Spawn();.
				m_iHealth = ZombieSurvivorRespawnHealth.GetInt();
			}
			else
			{
				m_iHealth = m_iMaxHealth;
			}
		}
	}

	return alive;
}


//--------------------------------------------------------------------------------------------------------
class BossKilledMusic
{
public:

	BossKilledMusic( ZombieClassType bossType )
	{
		m_bossType = bossType;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if( !CTerrorGameRules::HasPlayerControlledZombies() && survivor->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if ( survivor->GetMusic() )
		{
			survivor->GetMusic()->OnBossDefeated(m_bossType);
		}
		return true;
	}
	ZombieClassType m_bossType;
};


//--------------------------------------------------------------------------------------------------------
void StopTankMusic( void )
{
	BossKilledMusic music(ZOMBIE_TANK);
	ForEachTerrorPlayer( music );
}


//--------------------------------------------------------------------------------------------------------
// BUGBUG - This is not called when the player enters 'kill' or 'explode' from the command line
// the signatures of the virtual function does not match this. Not changing it now, because game logic uses
// this function to shuffle the players between teams.
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CommitSuicide( bool bExplode )
{
	if ( IsGhost() )
	{
		State_Transition( STATE_OBSERVER_MODE );
		return;
	}

	BaseClass::CommitSuicide( bExplode );
}


//--------------------------------------------------------------------------------------------------------
class ObserverCollector
{
	CTerrorPlayer *m_target;
public:
	ObserverCollector( CTerrorPlayer *target )
	{
		m_target = target;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->State_Get() == STATE_OBSERVER_MODE && player->GetObserverTarget() == m_target )
		{
			if( player->GetObserverMode() == OBS_MODE_CHASE || player->GetObserverMode() == OBS_MODE_IN_EYE )
			{
				m_observers.AddToTail( player );
			}
		}

		return true;
	}

	CUtlVector< CTerrorPlayer * > m_observers;
};


//--------------------------------------------------------------------------------------------------------
class ZombieReplacement
{
	ZombieClassType m_class;
	Vector m_position, m_velocity;
	QAngle m_angles;
	int m_health;
	float m_healthBuffer;
	bool m_wasAlive;
	bool m_isIncapacitated;
	gender_t m_gender;

	CTerrorWeapon *m_activeWeapon;
	CUtlVector< CTerrorWeapon * > m_weapons;
	int m_ammo[MAX_AMMO_SLOTS];

	//--------------------------------------------------------------------------------------------------------
	// Pounce status
	CTerrorPlayer *m_pounceVictim;
	int m_pounceHealth;
	int m_iBloodyHandsLevel;

	//--------------------------------------------------------------------------------------------------------
	// Tongue victim status
	CTerrorPlayer *m_tongueVictim;

	//--------------------------------------------------------------------------------------------------------
	// Jockey ride victim status
	CTerrorPlayer *m_jockeyVictim;

	//--------------------------------------------------------------------------------------------------------
	// Pummel victim status
	CTerrorPlayer *m_pummelVictim;
	CTerrorPlayer *m_queuedPummelVictim;

	CTerrorPlayer *m_carryVictim;


	CBaseAbility *m_customAbility;

	bool isOnFire;

	CUtlVector< CTerrorPlayer * > m_observers;

public:
	void Save( CTerrorPlayer *player )
	{
		ObserverCollector collector( player );
		ForEachTerrorPlayer( collector );
		m_observers = collector.m_observers;

		m_class = player->GetClass();

		// save off position, health, weapons, etc
		m_position = player->GetAbsOrigin();
		m_velocity = player->GetAbsVelocity();
		m_angles = player->GetAbsAngles();

		m_health = player->GetHealth();
		m_healthBuffer = player->GetHealthBuffer();
		m_wasAlive = player->IsAlive();
		m_isIncapacitated = player->m_isIncapacitated;
		m_gender = player->GetGender();

		m_activeWeapon = player->GetActiveTerrorWeapon();
		for ( int i=WEAPON_NONE+1; i<WEAPON_MAX; ++i )
		{
			CTerrorWeapon *weapon = player->GetTerrorWeapon( (CSWeaponID)i );
			if ( weapon )
			{
				player->Weapon_Detach( weapon );
				m_weapons.AddToTail( weapon );
			}
		}

		for ( int i=0; i<MAX_AMMO_SLOTS; ++i )
		{
			m_ammo[i] = player->GetAmmoCount( i );
		}

		CBaseViewModel *vm = player->GetViewModel();
		if ( vm )
		{
			vm->AddEffects( EF_NODRAW );
		}

		m_pounceVictim = player->m_pounceVictim.Get();
		player->m_pounceVictim.Set( NULL );
		m_pounceHealth = player->m_pounceHealth;
		m_iBloodyHandsLevel = player->m_iBloodyHandsLevel;

		m_tongueVictim = player->m_tongueVictim.Get();
		player->m_tongueVictim.Set( NULL );

		m_jockeyVictim = player->m_jockeyVictim.Get();
		player->m_jockeyVictim.Set( NULL );

		m_pummelVictim = player->m_pummelVictim.Get();
		player->m_pummelVictim.Set( NULL );

		m_queuedPummelVictim = player->m_queuedPummelVictim.Get();
		player->m_queuedPummelVictim.Set( NULL );

		m_carryVictim = player->m_carryVictim.Get();
		player->m_carryVictim.Set( NULL );


		m_customAbility = player->m_customAbility.Get();
		player->m_customAbility.Set( NULL );

		isOnFire = player->IsOnFire();
	}

	void Restore( CTerrorPlayer *oldPlayer, CTerrorPlayer *player )
	{
		// Join survivors and spawn
		player->HandleCommand_JoinTeam( TEAM_ZOMBIE, INVALID_SURVIVOR_CHARACTER, true );
		if ( m_wasAlive )
		{
			g_ZombieClass = m_class;
			g_ZombieReplacementGender = m_gender; // Used in Spawn() to set the proper boomer gender

			player->State_Transition( STATE_ACTIVE );
			player->Spawn();

			g_ZombieReplacementGender = GENDER_NONE;

			// remove the new custom ability that was just created, since we'll be getting one back from the restore
			if ( player->GetCustomAbility() )
			{
				UTIL_Remove( player->GetCustomAbility() );
			}
		}
		else
		{
			player->State_Transition( STATE_OBSERVER_MODE );
		}

		// restore position, health, weapons, etc
		if ( m_wasAlive )
		{
			player->SetHealth( m_health );
			player->SetHealthBuffer( m_healthBuffer );
			player->m_isIncapacitated = m_isIncapacitated;
		}

		player->RemoveAllWeapons();
		for ( int i=0; i<m_weapons.Count(); ++i )
		{
			player->Weapon_Equip( m_weapons[i] );
		}
		if ( m_activeWeapon )
		{
			player->Weapon_Switch( m_activeWeapon );
		}

		for ( int i=0; i<MAX_AMMO_SLOTS; ++i )
		{
			player->SetAmmoCount( m_ammo[i], i );
		}

		player->Teleport( &m_position, &m_angles, &m_velocity );

		player->m_customAbility = m_customAbility;
		if ( m_customAbility )
		{
			// We just want CBaseAbility to update it's owner.
			m_customAbility->OnOwnerChanged( player );
		}

		player->m_iBloodyHandsLevel = m_iBloodyHandsLevel;

		player->m_pounceVictim = m_pounceVictim;
		if ( m_pounceVictim )
		{
			m_pounceVictim->m_pounceAttacker = player;
			player->m_isAttemptingToPounce = false;
			player->m_isPouncedOnVictim = true;
			player->m_pounceHealth = m_pounceHealth;
			player->m_pounceDamageTimer.Start( ZombiePounceDamageDelay.GetFloat() );

			m_pounceVictim->DoAnimationEvent( PLAYERANIMEVENT_POUNCEDON );
			player->DoAnimationEvent( PLAYERANIMEVENT_HUNTER_POUNCING );
		}

		player->m_tongueVictim = m_tongueVictim;
		if ( m_tongueVictim )
		{
			m_tongueVictim->m_tongueOwner = player;

			CTongue *tongue = dynamic_cast< CTongue * >(m_customAbility);
			if ( tongue )
			{
				CBaseEntity *pEntity = tongue->m_potentialTarget.Get();
				if ( pEntity == oldPlayer )
				{
					tongue->m_potentialTarget = player;
				}
				pEntity = tongue->m_currentTipTarget.Get();
				if ( pEntity == oldPlayer )
				{
					tongue->m_currentTipTarget = player;
				}
			}
		}

		player->m_jockeyVictim = m_jockeyVictim;
		if ( m_jockeyVictim )
		{
			m_jockeyVictim->m_jockeyAttacker = player;

			player->DoAnimationEvent( PLAYERANIMEVENT_JOCKEY_RIDING );
			m_jockeyVictim->DoAnimationEvent( PLAYERANIMEVENT_RIDDEN );

		}

		player->m_pummelVictim = m_pummelVictim;
		if ( m_pummelVictim )
		{
			m_pummelVictim->m_pummelAttacker = player;

			m_pummelVictim->SetParent ( player );

			player->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUND );
			m_pummelVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUNDED_ME );
		}

		if ( m_queuedPummelVictim )
		{
			m_pummelVictim = m_queuedPummelVictim;

			player->m_pummelVictim = m_pummelVictim;
			m_pummelVictim->m_pummelAttacker = player;

			m_pummelVictim->SetParent ( player );

			player->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUND );
			m_pummelVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUNDED_ME );
		}

		player->m_carryVictim = m_carryVictim;
		if ( m_carryVictim )
		{
			m_carryVictim->m_carryAttacker = player;

			m_carryVictim->SetParent ( player );

			m_carryVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_CARRYING_ME );
		}


		if ( isOnFire )
		{
			player->Ignite( 9999.0f, false );
		}

		for ( int i=0; i<m_observers.Count(); ++i )
		{
			m_observers[i]->SetObserverTarget( player );
		}
	}
};

ConVar hack_elevator_z_offset( "hack_elevator_z_offset", "10", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
class SurvivorReplacement
{
	SurvivorCharacterType m_character;
	Vector m_position, m_velocity;
	QAngle m_angles;
	int m_health;
	float m_healthBuffer;
	int m_reviveCount;
	bool m_wasAlive;
	bool m_wasGoingToDie;
	MoveType_t m_moveType;
	Vector m_vecLadderNormal;
	bool m_bDrawViewmodel;
	bool m_nodrawViewmodel;
	bool m_bDucked;
	bool m_bDucking;
	bool m_FL_DUCKING;
	bool m_hasDoneOnLeavingCheckpoint;
	bool m_missionStartMusicPlayed;

	// Animation
	Activity m_mainActivity;

	int   m_iCustomSequence;
	float m_fCustomSequenceCycle;

	CTerrorWeapon *m_activeWeapon;
	CUtlVector< CTerrorWeapon * > m_weapons;
	int m_ammo[MAX_AMMO_SLOTS];
	CSWeaponID m_iLastPrimaryWeaponID;
	int m_nLastPrimaryWeaponAmmo;
	CSWeaponID m_iLastSecondaryWeaponID;
	bool m_bLastHadElites;
	CHandle< CTerrorWeapon > m_hRestoreSecondaryWeapon;

	//--------------------------------------------------------------------------------------------------------
	// Incap/Hanging status
	bool m_isIncapacitated;
	CTerrorPlayer *m_reviveOwner;
	Vector m_reviveInitialForward;							// Initial forward vector of our reviver
	Vector m_reviveOrigin;									// Initial origin of our reviver
	int m_currentReviveCount;
	bool m_bIsOnThirdStrike;
	int m_preIncapacitatedHealth;
	int m_preIncapacitatedHealthBuffer;
	bool m_hasHangPos;
	bool m_isHangingFromLedge;								// are we hanging from a ledge?
	bool m_isFallingFromLedge;								// are we falling to our death after letting go?
	IntervalTimer m_hangTimer;								// how long we have been hanging
	Vector m_hangAirPos;									// position we were at when we decided to grab a ledge
	Vector m_hangPos;										// where we are hanging onto the ledge
	Vector m_hangStandPos;									// where we'll be if we get pulled up from the ledge
	Vector m_hangNormal;									// surface normal that we're hanging against
	bool m_canLetGoOfLedge;									// are we allowed to let go from the ledge?
	Vector m_fallPos;										// m_hangPos can be embedded in a solid if the ledge is diagonal.  This is where we can fall from.
	Vector m_landingPos;									// where we thought we'd hit if we hadn't grabbed
	EHANDLE m_grabbedEntity;
	Vector m_grabbedEntityOrigin;
	QAngle m_grabbedEntityAngles;

	//--------------------------------------------------------------------------------------------------------
	// IT status
	CountdownTimer m_itTimer;
	bool m_wasIt;
	bool m_bVIPTarget;
	bool m_bGnomeHealTarget;

	//--------------------------------------------------------------------------------------------------------
	// Pounce status
	CTerrorPlayer *m_pounceAttacker;
	IntervalTimer m_pounceDurationTimer;

	//--------------------------------------------------------------------------------------------------------
	// Pummel status
	CTerrorPlayer *m_pummelAttacker;
	CTerrorPlayer *m_queuedPummelAttacker;

	//--------------------------------------------------------------------------------------------------------
	// Carry status
	CTerrorPlayer *m_carryAttacker;

	//--------------------------------------------------------------------------------------------------------
	// Tongue victim status
	CTerrorPlayer *m_tongueOwner;
	IntervalTimer m_tongueVictimTimer;
	bool m_isHangingFromTongue;
	bool m_reachedTongueOwner;
	bool m_isProneTongueDrag;
	int m_chokingType;
	CountdownTimer m_chokeTimer;
	IntervalTimer m_chokeDurationTimer;
	bool m_hasSaidScenarioJoin;

	//--------------------------------------------------------------------------------------------------------
	// Jockey status
	CTerrorPlayer *m_jockeyAttacker;

	int m_nPlayerLocked;

	EHANDLE m_viewEntity;
	EHANDLE m_positionEntity;

	CUtlVector< CTerrorPlayer * > m_observers;

	CHandle<CFuncElevator>	m_hElevator;

public:
	void Save( CTerrorPlayer *player )
	{
		ObserverCollector collector( player );
		ForEachTerrorPlayer( collector );
		m_observers = collector.m_observers;

		m_character = player->GetCharacter();

		// Save the lock/unlock state.
		//m_nPlayerLocked = player->GetPlayerLocked();

		// save off position, health, weapons, etc
		m_position = player->GetAbsOrigin();
		m_velocity = player->GetAbsVelocity();
		m_angles = player->GetAbsAngles();
		m_moveType = player->GetMoveType();
		m_vecLadderNormal = player->GetLadderNormal();
		m_bDrawViewmodel = player->m_Local.m_bDrawViewmodel;
		m_bDucked = player->m_Local.m_bDucked;
		m_bDucking = player->m_Local.m_bDucking;
		m_FL_DUCKING = (player->GetFlags() & FL_DUCKING) != 0;
		m_hasDoneOnLeavingCheckpoint = player->m_hasDoneOnLeavingCheckpoint;
		m_missionStartMusicPlayed = player->m_missionStartMusicPlayed;

		m_mainActivity = player->GetMainActivity();

		m_iCustomSequence = player->GetPlayerAnimState()->GetCustomSequence();
		m_fCustomSequenceCycle = player->GetCycle();

		m_health = player->GetHealth();
		m_healthBuffer = player->GetHealthBuffer();
		m_reviveCount = player->GetCurrentReviveCount();
		m_wasAlive = player->IsAlive();
		m_wasGoingToDie = player->IsGoingToDie();

		m_iLastPrimaryWeaponID = player->GetLastPrimaryWeaponID();
		m_nLastPrimaryWeaponAmmo = player->GetLastPrimaryWeaponAmmo();
		m_iLastSecondaryWeaponID = player->GetLastSecondaryWeaponID();
		m_bLastHadElites = player->GetLastHadElites();

		m_hElevator = player->GetElevator();

		m_hRestoreSecondaryWeapon = player->m_hRestoreSecondaryWeapon;
		if ( m_hRestoreSecondaryWeapon.Get() )
		{
			// Don't want this weapon deleted with its parent
			m_hRestoreSecondaryWeapon->SetParent( NULL );
		}

		m_activeWeapon = player->GetActiveTerrorWeapon();
		if ( m_activeWeapon )
		{
			m_nodrawViewmodel = m_activeWeapon->IsEffectActive( EF_NODRAW );
		}
		for ( int i=WEAPON_NONE+1; i<WEAPON_MAX; ++i )
		{
			CTerrorWeapon *weapon = player->GetTerrorWeapon( (CSWeaponID)i );
			if ( weapon )
			{
				player->Weapon_Detach( weapon );
				m_weapons.AddToTail( weapon );
			}
		}

		for ( int i=0; i<MAX_AMMO_SLOTS; ++i )
		{
			m_ammo[i] = player->GetAmmoCount( i );
		}

		CBaseViewModel *vm = player->GetViewModel();
		if ( vm )
		{
			vm->AddEffects( EF_NODRAW );
		}

		m_isIncapacitated = player->m_isIncapacitated;
		m_reviveOwner = player->m_reviveOwner.Get();
		player->m_reviveOwner.Set( NULL );
		m_reviveInitialForward = player->m_reviveInitialForward;
		m_reviveOrigin = player->m_reviveOrigin;
		m_currentReviveCount = player->m_currentReviveCount;
		m_bIsOnThirdStrike = player->m_bIsOnThirdStrike;
		m_preIncapacitatedHealth = player->m_preIncapacitatedHealth;
		m_preIncapacitatedHealthBuffer = player->m_preIncapacitatedHealthBuffer;
		m_hasHangPos = player->m_hasHangPos;
		m_isHangingFromLedge = player->m_isHangingFromLedge;
		m_isFallingFromLedge = player->m_isFallingFromLedge;
		m_hangTimer = player->m_hangTimer;
		m_hangAirPos = player->m_hangAirPos;
		m_hangPos = player->m_hangPos;
		m_hangStandPos = player->m_hangStandPos;
		m_hangNormal = player->m_hangNormal;
		m_canLetGoOfLedge = player->m_canLetGoOfLedge;
		m_fallPos = player->m_fallPos;
		m_landingPos = player->m_landingPos;
		m_grabbedEntity = player->m_grabbedEntity;
		m_grabbedEntityOrigin = player->m_grabbedEntityOrigin;
		m_grabbedEntityAngles = player->m_grabbedEntityAngles;

		m_itTimer = player->m_itTimer;
		m_wasIt = player->m_wasIt;
		m_bVIPTarget = player->m_bVIPTarget;
		m_bGnomeHealTarget = player->m_bGnomeHealTarget;

		m_pounceAttacker = player->m_pounceAttacker.Get();
		player->m_pounceAttacker.Set( NULL );
		m_pounceDurationTimer = player->m_pounceDurationTimer;

		m_pummelAttacker = player->m_pummelAttacker.Get();
		player->m_pummelAttacker.Set( NULL );
		m_queuedPummelAttacker = player->m_queuedPummelAttacker.Get();
		player->m_queuedPummelAttacker = NULL;

		m_carryAttacker = player->m_carryAttacker.Get();
		player->m_carryAttacker.Set( NULL );

		m_tongueOwner = player->m_tongueOwner.Get();
		player->m_tongueOwner.Set( NULL );
		m_tongueVictimTimer = player->m_tongueVictimTimer;
		m_isHangingFromTongue = player->m_isHangingFromTongue;
		m_reachedTongueOwner = player->m_reachedTongueOwner;
		m_isProneTongueDrag = player->m_isProneTongueDrag;
		m_chokingType = player->m_chokingType;
		m_chokeTimer = player->m_chokeTimer;
		m_chokeDurationTimer = player->m_chokeDurationTimer;

		m_jockeyAttacker = player->GetJockeyAttacker();
		player->SetJockeyAttacker( NULL );

		if ( player->m_vocalizer )
		{
			m_hasSaidScenarioJoin = player->m_vocalizer->HasSaidScenarioJoin();
		}

		m_viewEntity = player->GetViewEntity();
		m_positionEntity = player->GetPlayerPositionEntity();
		player->SetPlayerPositionEntity( NULL );
		if ( m_positionEntity == player )
		{
			m_positionEntity.Set( NULL );
		}

		m_nPlayerLocked = player->GetPlayerLocked();
	}

	void Restore( CTerrorPlayer *oldPlayer, CTerrorPlayer *player )
	{
		// Join survivors and spawn
		player->HandleCommand_JoinTeam( TEAM_SURVIVOR, m_character, true );
		if ( m_wasAlive )
		{
			player->m_missionStartMusicPlayed = oldPlayer->m_missionStartMusicPlayed;
			player->State_Transition( STATE_ACTIVE );
			player->Spawn();
		}
		else
		{
			player->State_Transition( STATE_OBSERVER_MODE );
		}

		// restore position, health, weapons, etc
		if ( m_wasAlive )
		{
			player->SetHealth( m_health );
			player->SetHealthBuffer( m_healthBuffer );
			player->SetCurrentReviveCount( m_reviveCount );
			player->SetIsGoingToDie( m_wasGoingToDie );
		}

		// Save the lock/unlock state.
		//player->SetPlayerLocked( m_nPlayerLocked );

		//player->NotifyFromElevator( m_hElevator );

		player->SetMoveType( m_moveType );
		player->SetLadderNormal( m_vecLadderNormal );
		player->m_Local.m_bDucked = m_bDucked;
		player->m_Local.m_bDucking = m_bDucking;
		if ( m_FL_DUCKING )
		{
			player->AddFlag( FL_DUCKING );
		}
		player->m_Local.m_bDrawViewmodel = m_bDrawViewmodel;
		player->m_hasDoneOnLeavingCheckpoint = m_hasDoneOnLeavingCheckpoint;
		player->m_missionStartMusicPlayed = m_missionStartMusicPlayed;

		player->SetLastPrimaryWeaponID( m_iLastPrimaryWeaponID );
		player->SetLastPrimaryWeaponAmmo( m_nLastPrimaryWeaponAmmo );
		player->SetLastSecondaryWeaponID( m_iLastSecondaryWeaponID );
		player->SetLastHadElites( m_bLastHadElites );
		player->m_hRestoreSecondaryWeapon = m_hRestoreSecondaryWeapon;

		// Teleport the player before equipping weapons, in case any weapons are dropped as part of the equipping process
		if ( m_hElevator )
		{
			m_position.z += hack_elevator_z_offset.GetFloat();
		}
		player->Teleport( &m_position, &m_angles, &m_velocity );

		player->RemoveAllWeapons();
		for ( int i=0; i<m_weapons.Count(); ++i )
		{
			player->Weapon_Equip( m_weapons[i] );
		}
		if ( m_activeWeapon )
		{
			player->Weapon_Switch( m_activeWeapon );
			if ( m_nodrawViewmodel && !player->IsBot() )	// bots shouldn't have nodraw weapons. Supposedly this fixes taking over a bot while on a ladder making your viewmodel visible.
			{
				m_activeWeapon->AddEffects( EF_NODRAW );
			}
		}

		for ( int i=0; i<MAX_AMMO_SLOTS; ++i )
		{
			player->SetAmmoCount( m_ammo[i], i );
		}

		player->m_isIncapacitated = m_isIncapacitated;
		player->m_reviveOwner = m_reviveOwner;
		if ( m_reviveOwner )
		{
			m_reviveOwner->m_reviveTarget = player;
		}
		player->m_reviveInitialForward = m_reviveInitialForward;
		player->m_reviveOrigin = m_reviveOrigin;
		player->m_currentReviveCount = m_currentReviveCount;
		player->m_bIsOnThirdStrike = m_bIsOnThirdStrike;
		player->m_preIncapacitatedHealth = m_preIncapacitatedHealth;
		player->m_preIncapacitatedHealthBuffer = m_preIncapacitatedHealthBuffer;
		player->m_hasHangPos = m_hasHangPos;
		player->m_isHangingFromLedge = m_isHangingFromLedge;
		player->m_isFallingFromLedge = m_isFallingFromLedge;
		player->m_hangTimer.CopyFrom( m_hangTimer );
		player->m_hangAirPos = m_hangAirPos;
		player->m_hangPos = m_hangPos;
		player->m_hangStandPos = m_hangStandPos;
		player->m_hangNormal = m_hangNormal;
		player->m_canLetGoOfLedge = m_canLetGoOfLedge;
		player->m_fallPos = m_fallPos;
		player->m_landingPos = m_landingPos;
		player->m_grabbedEntity = m_grabbedEntity;
		player->m_grabbedEntityOrigin = m_grabbedEntityOrigin;
		player->m_grabbedEntityAngles = m_grabbedEntityAngles;

		player->m_itTimer.CopyFrom( m_itTimer );
		player->m_wasIt = m_wasIt;
		player->m_bVIPTarget = m_bVIPTarget;
		player->m_bGnomeHealTarget = m_bGnomeHealTarget;

		player->m_pounceAttacker = m_pounceAttacker;
		if ( m_pounceAttacker )
		{
			m_pounceAttacker->m_pounceVictim = player;

			player->GetPlayerAnimState()->DoAnimationEvent( PLAYERANIMEVENT_POUNCEDON );
			m_pounceAttacker->DoAnimationEvent( PLAYERANIMEVENT_HUNTER_POUNCING );
		}
		player->m_pounceDurationTimer = m_pounceDurationTimer;

		player->m_pummelAttacker = m_pummelAttacker;
		if ( m_pummelAttacker )
		{
			m_pummelAttacker->OnStartPummelingSurvivor( player );
			m_pummelAttacker->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUND );
			player->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUNDED_ME );
		}

		player->m_carryAttacker = m_carryAttacker;
		if ( m_carryAttacker )
		{
			m_carryAttacker->m_carryVictim = player;
			m_carryAttacker->m_fSpecialAttachTime = 0.2f;
			m_carryAttacker->m_specialAttachTimer.Start( 0.2f );
			player->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_CARRYING_ME );
		}

		player->m_queuedPummelAttacker = m_queuedPummelAttacker;
		if ( m_queuedPummelAttacker )
		{
			m_queuedPummelAttacker->QueuePummelVictim( player, -1 );
		}

		player->SetJockeyAttacker( m_jockeyAttacker );
		if ( m_jockeyAttacker )
		{
			m_jockeyAttacker->SetJockeyVictim( player );
			m_jockeyAttacker->SetAbsOrigin( player->GetAbsOrigin() );

			m_jockeyAttacker->SetParent( player );
			m_jockeyAttacker->SetMoveType ( MOVETYPE_NONE );

			player->GetPlayerAnimState()->DoAnimationEvent( PLAYERANIMEVENT_RIDDEN );
		}

		player->m_tongueOwner = m_tongueOwner;
		if ( m_tongueOwner )
		{
			m_tongueOwner->m_tongueVictim = player;
			CTongue *tongue = dynamic_cast< CTongue * >(m_tongueOwner->GetCustomAbility());
			if ( tongue )
			{
				if ( tongue->m_potentialTarget.Get() == oldPlayer )
				{
					tongue->m_potentialTarget = player;
				}
				if ( tongue->m_currentTipTarget.Get() == oldPlayer )
				{
					tongue->m_currentTipTarget = player;
				}
			}

			player->DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_ATTACKED );
		}
		player->m_tongueVictimTimer.CopyFrom( m_tongueVictimTimer );
		player->m_isHangingFromTongue = m_isHangingFromTongue;
		player->m_reachedTongueOwner = m_reachedTongueOwner;
		player->m_isProneTongueDrag = m_isProneTongueDrag;
		player->m_chokingType = m_chokingType;
		player->m_chokeTimer = m_chokeTimer;
		player->m_chokeDurationTimer = m_chokeDurationTimer;

		if ( player->m_vocalizer )
		{
			player->m_vocalizer->SetHasSaidScenarioJoin( m_hasSaidScenarioJoin );
		}

		CBaseEntity *pViewEntity = m_viewEntity.Get();
		if ( pViewEntity )
		{
			if ( pViewEntity == oldPlayer )
			{
				pViewEntity = player;
			}
			else if ( pViewEntity->ClassMatches( "point_deathfall_camera" ) || 
					  pViewEntity->ClassMatches( "point_viewcontrol_survivor" ) ||
					  pViewEntity->ClassMatches( "point_viewcontrol" ) ) // TODO: Remove this once all the intros have changed to point_viewcontrol_survivor
			{
				// Transfer the camera's ownership to this new player
				variant_t dummy;
				pViewEntity->AcceptInput( "Disable", oldPlayer, NULL, dummy, 0 );
				pViewEntity->AcceptInput( "Enable", player, NULL, dummy, 0 );
			}
			else if ( pViewEntity->ClassMatches( "point_viewcontrol_multiplayer" ) )
			{
				// Remove the old player and add the new one
				variant_t dummy;
				pViewEntity->AcceptInput( "RemovePlayer", oldPlayer, NULL, dummy, 0 );
				pViewEntity->AcceptInput( "AddPlayer", player, NULL, dummy, 0 );
			}
		}
		player->SetViewEntity( pViewEntity );

		if ( m_positionEntity )
		{
			player->SetPlayerPositionEntity( dynamic_cast< CSurvivorPosition* >( m_positionEntity.Get() ) );
		}

		for ( int i=0; i<m_observers.Count(); ++i )
		{
			m_observers[i]->SetObserverTarget( player );
		}

		player->UpdateLastKnownArea();
		player->UpdateCollisionBounds();

		player->WarpToValidPositionIfStuck();

		if ( m_wasAlive )
		{
			player->GetMusic()->OnPlayerRestored( oldPlayer );
		}

		// The Lock/Unlock functions will set the player's locked flag
		if ( m_nPlayerLocked != 0 )
		{
			player->LockPlayerInPlace();
		}
		else
		{
			player->UnlockPlayer();
		}

		if ( m_iCustomSequence != -1 )
		{
			//Msg(" Setting sequence to %d, cycle %2.2f\n", m_iCustomSequence, m_fCustomSequenceCycle );
			player->GetPlayerAnimState()->SetCustomSequence( m_iCustomSequence, m_fCustomSequenceCycle );
		}
	}
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::WarpToValidPositionIfStuck( void )
{
	// Survivors can be embedded in the world while hanging from a ledge
	if ( !IsHangingFromLedge() )
	{
		trace_t trace;
		unsigned int solidMask = PlayerSolidMask();
		CTraceFilterSkipTeam traceFilter( this, COLLISION_GROUP_PLAYER_MOVEMENT, GetTeamNumber() );
		UTIL_TraceHull( GetAbsOrigin(), GetAbsOrigin(), WorldAlignMins(), WorldAlignMaxs(), solidMask, &traceFilter, &trace );

		bool bClear = ( trace.fraction == 1 && trace.allsolid != 1 && trace.startsolid != 1 );
		if ( !bClear )
		{
			Vector goodPos;
			if ( EntityPlacementTest( this, GetAbsOrigin(), goodPos, false, solidMask, &traceFilter ) )
			{
				DevMsg( "unsticking %s from %.1f %.1f %.1f to %.1f %.1f %.1f\n", GetPlayerName(),
					GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z,
					goodPos.x, goodPos.y, goodPos.z );
				SetAbsOrigin( goodPos );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ChangeTeam( int newTeam )
{
	int oldTeam = GetTeamNumber();
	if ( oldTeam != newTeam )
	{
		CTerrorPlayer *pReplacingBot = ReplaceWithBot();

		// 44371: We don't currently allow bot members on the zombie team, but player disconnects or team changes would add one here. 
		if ( CTerrorGameRules::HasPlayerControlledZombies() && pReplacingBot && pReplacingBot->IsBot() && pReplacingBot->GetTeamNumber() == TEAM_ZOMBIE )
		{
			// For tanks, re-run the tank lotto if the tank player changes team / quits
			if ( pReplacingBot->GetClass() == ZOMBIE_TANK )
			{
				// This is a transfer of ownership, so don't restart the invuln period
				TheDirector->TryOfferingTankBot( pReplacingBot, false );
			}
			else // For other infected bots, kill them off after their player leaves
			{
				pReplacingBot->TakeDamage( CTakeDamageInfo( this, this, pReplacingBot->GetHealth(), DMG_GENERIC ) );
			}
		}
	}

	BaseClass::ChangeTeam( newTeam );

	if ( IsASurvivorTeam( oldTeam ) )
	{
		g_ResponseQueueManager.GetQueue()->RemoveExpresserHost(this);

		if ( TheDirector->GetSessionManager()->IsWaitingForTeamReady() )
		{
			DeactivateMovementConstraint();
		}
	}

	if ( IsASurvivorTeam( newTeam ) )
	{
		g_ResponseQueueManager.GetQueue()->AddExpresserHost(this);
	}

	// Figure out which versus team we're on
	if ( newTeam == TEAM_SURVIVOR || newTeam == TEAM_ZOMBIE )
	{
		SetVersusTeam( TerrorGameRules()->GetVersusTeamFor(newTeam) );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnTeamChanged( int oldTeam )
{
	MEM_ALLOC_CREDIT();
	gm_bChangingTeamFromZombie = ( oldTeam == TEAM_ZOMBIE && GetTeamNumber() != TEAM_ZOMBIE );

	// Award templates are team specific, so remake them whenever the team changes.
	// Do this first, because PICKINGCLASS in this function is when we get spawned.  We need our templates
	// before we are spawned, since some have work to do on spawning.
	ThePlayerReporter->CreateAwardTemplatesForPlayer( this );

	if ( oldTeam == TEAM_ZOMBIE && m_zombieClass == ZOMBIE_TANK )
	{
		// in versus mode, a tank changing team is due to a player taking over that bot.  We don't want to stop the special tank brothers music in the finale
		if ( !( CTerrorGameRules::HasPlayerControlledZombies() && TheDirector->IsFinale() ) )
		{
			BossKilledMusic music(ZOMBIE_TANK);
			ForEachTerrorPlayer( music );
		}
	}

	SetWantsToPlay( false ); // this will be explicitly set after the team change, if desired

	if ( IsOnASurvivorTeam() && TerrorGameRules()->FPlayerCanRespawn( this ) )
	{
		Spawn();
	}
	else
	{
		State_Transition( STATE_OBSERVER_MODE );
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() && GetTeamNumber() == TEAM_ZOMBIE )
	{
		GetMusic()->Reset();
	}

	TheDirector->OnTeamChanged( this, oldTeam );

	gm_bChangingTeamFromZombie = false;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetTeamSwitchRule( void ) const
{
	// Check if this is a team on team game
	if ( CTerrorGameRules::IsTeamOnTeamMode() )
		return SWITCH_DENIED_TEAM_ON_TEAM_GAME;

	// Check if player has exceeded team swich limit
	if ( m_cTeamSwitches >= vs_max_team_switches.GetInt() )
		return SWITCH_DENIED_EXCEEDS_LIMIT;

	// Check that the scenario is active
	if ( !TheDirector->IsScenarioActive() )
		return SWITCH_DENIED_WAITING_FOR_PLAYERS;

	return SWITCH_ALLOWED;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::AutoSelectTeam( void )
{
	if ( gpGlobals->eLoadType == MapLoad_Background )
	{
		return true;
	}

	if ( !IsBot() )
	{
		UTIL_LogPrintf( "Human player %s auto-selecting team\n", GetPlayerName() );
		if ( TheDirector->IsTeamFull ( TEAM_SURVIVOR, CDirector::ALL_PLAYERS ) )
		{
			HandleCommand_JoinTeam( TEAM_ZOMBIE );

			// start dead - the system will respawn when ready
			State_Transition( STATE_OBSERVER_MODE );
		}
		else
		{
			HandleCommand_JoinTeam( TEAM_SURVIVOR );
		}
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
// start the boss approaching music for all Survivors (alive or dead)
class BossAttackMusic
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		if( !CTerrorGameRules::HasPlayerControlledZombies() && survivor->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if ( survivor->GetMusic() )
		{
			survivor->GetMusic()->OnBossApproaching();
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
// Picks start spot, calls Spawn(), etc
// Script policy switches. Zero restores the normal game behavior, including on plugin unload.
unsigned char g_PreserveCheckpointStats;
unsigned char g_PreserveGhostTime;

void CTerrorPlayer::RoundRespawn( void )
{
	ClearAllContexts();

	// In co-op mode checkpoint stats should only be reset for each round, not each spawn
	if ( !g_PreserveCheckpointStats && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		ResetCheckpointStats();
	}

	m_missionStartMusicPlayed = false;
		
	BaseClass::RoundRespawn();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ObserverRoundRespawn( void )
{
	BaseClass::ObserverRoundRespawn();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateMissionStats( void )
{
	// Calculate this at each checkpoint, rather than networking every shot fired
	m_checkpointAccuracy = m_checkpointRoundsFired ? (m_checkpointRoundsHit * 100) / m_checkpointRoundsFired : 0;

	PlayerReport *pCurrentReport = ThePlayerReporter->CreateOrFindCurrentReport( this );
	if ( !pCurrentReport )
		return;

	m_missionDeaths = pCurrentReport->m_deathCount;
	m_missionMedkitsUsed = pCurrentReport->m_firstAidKitsUsedOnSelf;
	m_missionPillsUsed = pCurrentReport->m_painPillsUsed;
	m_missionMolotovsUsed = pCurrentReport->m_molotovsThrown;
	m_missionPipebombsUsed = pCurrentReport->m_grenadesThrown;
	m_missionBoomerBilesUsed = pCurrentReport->m_boomerBilesThrown;
	m_missionAdrenalinesUsed = pCurrentReport->m_adrenalinesUsed;
	m_missionDefibrillatorsUsed = pCurrentReport->m_defibrillatorsUsed;
	m_missionMeleeKills = pCurrentReport->m_meleeKills;
	m_missionIncaps = pCurrentReport->m_incapacitatedCount;
	m_missionReviveOtherCount = pCurrentReport->m_revivedFriendCount;
	m_missionFirstAidShared = pCurrentReport->m_firstAidKitsUsedOnFriends;
	m_missionDamageTaken = pCurrentReport->GetTotalDamageTaken();
	m_missionAccuracy = pCurrentReport->GetAccuracy();
	m_missionHeadshotAccuracy = pCurrentReport->GetHeadshotAccuracy();

	for( int typeIndex = 0; typeIndex < AWARD_TYPE_COUNT; typeIndex++ )
	{
		m_missionAwardCounts.Set( typeIndex, pCurrentReport->m_awardsRecieved[typeIndex] );
	}

	for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
	{
		m_missionZombieKills.Set( typeIndex, pCurrentReport->m_zombiesKilled[typeIndex] );
	}
}

//--------------------------------------------------------------------------------------------------------
// Clear all checkpoint stats for this player
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResetCheckpointStats( void )
{
	m_checkpointMedkitsUsed = 0;
	m_checkpointPillsUsed = 0;
	m_checkpointMolotovsUsed = 0;
	m_checkpointPipebombsUsed = 0;
	m_checkpointBoomerBilesUsed = 0;
	m_checkpointAdrenalinesUsed = 0;
	m_checkpointDefibrillatorsUsed = 0;
	m_checkpointDamageTaken = 0;
	m_checkpointReviveOtherCount = 0;
	m_checkpointFirstAidShared = 0;
	m_checkpointIncaps = 0;
	m_checkpointDeaths = 0;
	m_checkpointDamageToTank = 0;
	m_checkpointDamageToWitch = 0;
	m_checkpointHeadshots = 0;
	m_checkpointAccuracy = 0;
	m_checkpointHeadshotAccuracy = 0;
	m_checkpointRoundsFired = 0;
	m_checkpointRoundsHit = 0;
	m_checkpointMeleeKills = 0;

	m_checkpointPZIncaps = 0;
	m_checkpointPZTankDamage = 0;
	m_checkpointPZHunterDamage = 0;
	m_checkpointPZSmokerDamage = 0;
	m_checkpointPZBoomerDamage = 0;
	m_checkpointPZJockeyDamage = 0;
	m_checkpointPZSpitterDamage = 0;
	m_checkpointPZChargerDamage = 0;

	m_checkpointPZKills = 0;
	m_checkpointPZPounces = 0;
	m_checkpointPZPushes = 0;
	m_checkpointPZTankPunches = 0;
	m_checkpointPZTankThrows = 0;
	m_checkpointPZHung = 0;
	m_checkpointPZPulled = 0;
	m_checkpointPZBombed = 0;
	m_checkpointPZVomited = 0;

	m_checkpointPZHighestDmgPounce = 0;
	m_checkpointPZLongestSmokerGrab = 0;
	m_checkpointPZLongestJockeyRide = 0;
	m_checkpointPZNumChargeVictims = 0; 

	for( int typeIndex = 0; typeIndex < AWARD_TYPE_COUNT; typeIndex++ )
	{
		m_checkpointAwardCounts.Set( typeIndex, 0 );
	}

	for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
	{
		m_checkpointZombieKills.Set( typeIndex, 0 );
	}
}

class PZSpawnMusic
{
public:
	PZSpawnMusic( int type )
	{
		m_type = type;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			switch ( m_type )
			{
			case ZOMBIE_BOOMER:
				player->GetMusic()->OnBoomerSpawn();
				break;
			case ZOMBIE_HUNTER:
				player->GetMusic()->OnHunterSpawn();
				break;
			case ZOMBIE_SMOKER:
				player->GetMusic()->OnSmokerSpawn();
				break;
			case ZOMBIE_JOCKEY:
				player->GetMusic()->OnHunterSpawn();  // @TODO: (cac) add jockey-specific spawn music
				break;
			case ZOMBIE_SPITTER:
				player->GetMusic()->OnHunterSpawn();  // @TODO: (sjb) add spitter-specific spawn music
				break;
			case ZOMBIE_CHARGER:
				player->GetMusic()->OnChargerSpawn();
				break;
			}
		}
		return true;
	}
	int m_type;
};

extern ConVar sv_disable_glow_survivors;
extern ConVar sv_disable_glow_faritems;
extern ConVar RescueDisabled;
extern ConVar ZombieNonHeadDamageFactorMultiplier;

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Spawn( void )
{
	auto original = [&]() -> void
	{
	MDLCACHE_CRITICAL_SECTION();
	VPROF_BUDGET( "CCSPlayer::Spawn", "ZOMBIE" );

	SetGlobalFadeScale( 0.0f );

	MarkAsNotSpectating();
	if ( m_populatedDeathEvent )
	{
		m_populatedDeathEvent->deleteThis();
		m_populatedDeathEvent = NULL;
	}

	if ( !m_isGhost )
	{
		for ( int i=0; i<NUM_SURVIVOR_CHARACTERS+1; ++i )
		{
			memset( &m_currentStats[i], 0, sizeof( PZStatsType ) );
		}
	}

	ShowViewPortPanel( PANEL_SPECGUI, false );

	m_shoveMaxCount = RandomInt( BoomerShoveMin.GetInt(), BoomerShoveMax.GetInt() );

	m_vomitStart = 0.0f;
	m_vomitFadeStart = 0.0f;

	m_bashedStart = 0.0f;

	m_salivaStart = 0.0f;

	m_flLastActionResetTime = 0.f;

	m_queuedBloodSplatters = 0;
	m_queuedMeleeSlashBloodSplatters = 0;
	m_queuedMeleeClubBloodSplatters = 0;
	m_queuedMudSplatters = 0;
	m_activeSet.RemoveAll();
	m_enteredNavAreaTimer.Invalidate();
	m_tankHintTimer.Invalidate();
	m_exposedArea = 0.0f;

	m_burnPercent = 0.0f;
	m_bbqPercent = 1.0f;
	m_iBloodyHandsLevel = 0;

	m_physicsDamageSupressionTimer.Invalidate();

	m_tugTarget = NULL;
	m_dragTarget.Set( NULL );
	m_dragOwner = NULL;
	m_dragOwnerLastPosition.Init();
	m_wasInAir = false;
	m_isIncapacitated = false;
	m_incapacitatedCause = NULL;
	m_incapacitatedTimer.Invalidate();
	m_selfReviveTimer.Invalidate();
	m_invulnerabilityTimer.Invalidate();
	m_noAvoidanceTimer.Invalidate();
	m_positionEntity.Set( NULL );

	m_isCalm = false;
	m_calmInhibit.Invalidate();
	m_killsWhileIncapacitated = 0;
	m_reviveOwner.Set( NULL );
	m_reviveTarget.Set( NULL );
	m_currentReviveCount = 0;
	m_missionReviveCount = 0;
	m_bIsOnThirdStrike = false;
	m_bIsFirstManOut = false;
	SetUse( &CTerrorPlayer::OnPlayerUse );
	m_itTimer.Invalidate();
	m_wasIt = false;
	m_bVIPTarget = false;
	m_bGnomeHealTarget = false;
	m_adrenalineTimer.Invalidate();
	m_bAdrenalineActive = false;
	m_getUpFromDefibTimer.Invalidate();
	m_stillMovementTimer.Invalidate();
	m_stillVisionTimer.Invalidate();
	m_eyeVel = QAngle( 0, 0, 0 );
	m_eyeAccel = QAngle( 0, 0, 0 );
	m_eyePriorAngles = QAngle( 0, 0, 0 );
	m_eyeTimestamp = 0.0f;
	m_frustration = 0;
	m_frustrationTimer.Start( ZombieFrustrationSpawnDelay.GetFloat() );
	m_shoveForce.Init();

	m_heroismTimer.Invalidate();

	m_pounceScreamTimer.Invalidate();

	m_downAndBeatenTimer.Invalidate();
	m_bleedingOutActive = false;

	m_preIncapacitatedHealth = 0;
	m_preIncapacitatedHealthBuffer = 0;
	m_hasHangPos = false;
	m_isHangingFromLedge = false;
	ResetLightingOrigin();
	m_isFallingFromLedge = false;
	m_isHangingFromTongue = false;
	m_reachedTongueOwner = false;
	m_isProneTongueDrag = false;
	m_hangTimer.Invalidate();
	m_hangAirPos.Init();
	m_hangPos.Init();
	m_fallPos.Init();
	m_hangStandPos.Init();
	m_hangNormal.Init();
	m_canLetGoOfLedge = false;
	m_grabArea = NULL;

	m_bSpecialFirmAttach = false;
	m_jockeyRotatedDesire = false;

	m_flTimeLastHurtBySpit = 0.0f;

	m_bSurvivorGlowEnabled = true;

	m_hInstancedScene = NULL;

	for( int typeIndex = 0; typeIndex < NUM_SURVIVOR_CHARACTERS; typeIndex++ )
	{
		m_deadSurvivorSeen[ typeIndex ] = false;
	}

	BaseClass::Spawn();

	OnSpawn();	// do shared respawn code here, where the client will run too

	if ( CTerrorGameRules::IsSurvivalMode() || ( !IsTransitioned() && !TheDirector->IsTransitionScenarioRestart() && survivor_respawn_with_guns.GetInt() != 0 ) )
	{
		// We're respawning from death during a campaign
		RestoreWeapons();
	}

	m_hasSpawned[ GetTeamNumber() % MAX_NAV_TEAMS ] = true;

	m_isInMissionStartArea = TheDirector->IsMissionStartMap();
	if ( m_isInMissionStartArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
		if ( area )
		{
			if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				m_isInMissionStartArea = false;
			}
		}
	}

	m_runTimer.Invalidate();
	m_runExertionTimer.Invalidate();
	m_isSneaking = false;
	m_intensity.Reset();
	m_isCoughing = false;
	m_visibleToThreatTimer.Invalidate();	// if timer never started, a threat has never seen us
	m_threatSeenTimer.Invalidate();			// if timer never started, we have never seen a threat
	m_pushedTimer.Invalidate();
	m_suppressAssistsTimer.Invalidate();
	m_vomitTimer.Invalidate();
	m_coughCloudTimer.Invalidate();
	m_pulledTimer.Invalidate();
	m_airTravelTimer.Invalidate();
	m_zombieStateUpdateTimer.Start(0.25f);
	DeactivateMovementConstraint();
	m_mobSpawningPlayer = NULL;
	m_burningPlayer = NULL;
	m_punchedByInfectedTimer.Invalidate();
	m_previousInjuredTime = -1.0f;
	m_previousFiredWeaponTime = -1.0f;
	m_lastInjuredTimer.Invalidate();
	m_lastBurnTimer.Invalidate();
	m_lastInjuredByEnemyTimer.Invalidate();
	m_jumpSupressedUntil = -1;

	SetSolid( SOLID_BBOX );
	RemoveFlag( FL_FROZEN );

	ClearZoomOwner();
	SetFOV( this, 0 );

	// Clear the punch angles and velocity.
	m_Local.m_vecPunchAngle = vec3_angle;
	m_Local.m_vecPunchAngleVel = vec3_angle;

	m_friendlyFireAttacker = SURVIVOR_GAMBLER;
	m_friendlyFireDelayTimer.Invalidate();
	m_painSurpressionTimer.Invalidate();
	m_friendlyFireDamageType = 0;
	m_friendlyFireWeaponName[0] = 0;

	m_staggerTimer.Invalidate();
	m_staggerStart.Init();
	m_staggerDir.Init();
	m_staggerDist = 0.0f;

	m_iQueuedStaggerType = -1;

	m_tugTimer.Invalidate();
	m_tugStart.Init();
	m_tugDir.Init();
	m_tugDist = 0.0f;

	m_bSkippingOuttro = false;

	m_PZEndGameVote = kPZEndGamePanelVote_None;

	if (GetTeamNumber() == TEAM_ZOMBIE)
	{	
		m_bHasNightVision = true;
		m_bNightVisionOn = false;
	}
	else
	{
		m_bHasNightVision = false;
		m_bNightVisionOn = false;

		TheDirector->OnSurvivorAdded( this );

		m_flLastMovement = gpGlobals->curtime;
	}
	m_bIdleWhenTakingOverBot = false;

	m_outsideActiveSetTimer.Start();

	// Let the client run a Spawn
	CRecipientFilter filter;
	filter.MakeReliable();
	filter.AddRecipient( this );
	UserMessageBegin( filter, "Spawn" );
		WRITE_BYTE( GetTeamNumber() );
	MessageEnd();

	// remove blood splatters (bots are ignored)
	for( int i=1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );
		if ( !player || player == this || player->IsBot() )
			continue;

		if ( player->GetObserverMode() == OBS_MODE_IN_EYE && player->GetObserverTarget() == this )
		{
			filter.AddRecipient( player );
		}
	}
	UserMessageBegin( filter, "SplatterClear" );
	MessageEnd();

	m_isCulling = false;
	m_stunTimer.Invalidate();
	m_airMovementRestricted = false;
	m_currentGhostMaterializationTime = m_nextGhostMaterializationTime;
	m_nextGhostMaterializationTime = 0.0f;
	m_survivorsLineOfScrimmageDistance = 0.0f;

	SetHealthBuffer( 0.0f );
	m_isGoingToDie = false;

	ApplyHealthModifications();

	m_noiseLevel = 0.0f;
	m_noiseLevelTime = gpGlobals->curtime;
	m_noiseLevelLatch = 0;
	m_reloadVocalized = false;

	m_deafenAmount = 0;
	m_deafenTimer.Invalidate();
#ifdef CLIENT_DLL
	enginesound->SetPlayerDSP( filter, 0, true );
#else
	enginesound->SetPlayerDSP( filter, 0, false );
#endif

	// remember where we spawned	
	m_spawnPos = WorldSpaceCenter();
	m_spawnArea = (TerrorNavArea *)TheNavMesh->GetNavArea( m_spawnPos );

	m_surpressDeathMessage = false;
	m_didAbort = false;

	if (GetTeamNumber() == TEAM_ZOMBIE)
	{

		float deadDuration = 0.0f;

		if ( m_timeOfDeath > 0.0f )
		{
			++m_deadCount;

			deadDuration = gpGlobals->curtime - m_timeOfDeath;
			Assert( deadDuration >= 0 );

			if ( deadDuration < m_minDeadDuration )
			{
				m_minDeadDuration = deadDuration;
			}

			if ( deadDuration > m_maxDeadDuration )
			{
				m_maxDeadDuration = deadDuration;
			}

			m_totalDeadDuration += deadDuration;

			m_timeOfDeath = 0.0f;
		}

		if ( CTerrorGameRules::HasPlayerControlledZombies() && !IsBot() && !m_bBeingRelocated && g_ZombieClass != ZOMBIE_TANK )
		{
			//This will find our least played class that is also allowed to spawn.
			m_zombieClass = 0;
			g_ZombieClass = (ZombieClassType)FindLeastPlayedZombieClass( true );

			// Let the challenge mode override
			g_ZombieClass = (ZombieClassType)TheDirector->GetChallengeMode()->ConvertZombieClass( g_ZombieClass );
		}

		// assign the kind of zombie this is
		SetClass( g_ZombieClass );
		
		m_classSpawnCount.Set( (int)g_ZombieClass, m_classSpawnCount[(int)g_ZombieClass] + 1 );

		if ( !IsBot() && ZombiePlayerZombieDebug.GetBool() )
		{
			DevMsg( "Player %s spawned as %s after waiting %3.2f seconds\n", GetPlayerName(), GetClassString(), deadDuration );
		}

		if ( IsGhost() )
		{
			EmitPrivateSound( "PlayerZombie.BecomeGhost" );
		}

		// start boomer gurgling
		if ( IsA( ZOMBIE_BOOMER ) )
		{
			if( RandomInt(1,100) < BoomerLeakerChance.GetInt() )
			{
				SetVariantType( VARIANT_BOOMER_LEAKER );
			}

			if ( !IsGhost() )
			{
				EmitTrackedSound( "BoomerZombie.Gurgle" );

				PZSpawnMusic pzMusic(ZOMBIE_BOOMER);
				ForEachSurvivor(pzMusic);
				Vocalize("BoomerZombie.Alert");

#if defined( GAME_DLL )
				if( GetVariantType() == VARIANT_BOOMER_LEAKER )
				{
					ClientPrint( this, HUD_PRINTCENTER, "YOU ARE A LEAKER!" );
				}
#endif

				// Register this boomer with the visibility monitor.
				VisibilityMonitor_AddEntity( this, BoomerNearDist.GetFloat(), &CTerrorPlayer::BoomerVisibilityMonitorCallback, NULL );
			}
		}
		else if ( IsA( ZOMBIE_SMOKER ) )
		{
			if ( !IsGhost() )
			{
				PZSpawnMusic pzMusic(ZOMBIE_SMOKER);
				ForEachSurvivor(pzMusic);
				Vocalize("SmokerZombie.Alert");
			}
		}
		else if ( IsA( ZOMBIE_HUNTER ) )
		{
			if ( !IsGhost() )
			{
				PZSpawnMusic pzMusic(ZOMBIE_HUNTER);
				ForEachSurvivor(pzMusic);
				Vocalize("HunterZombie.Alert");

			}
		}
		else if ( IsA( ZOMBIE_JOCKEY ) )
		{
			if ( !IsGhost() )
			{
				PZSpawnMusic pzMusic(ZOMBIE_JOCKEY);
				ForEachSurvivor(pzMusic);
				Vocalize("JockeyZombie.Alert");

			}
		}
		else if ( IsA( ZOMBIE_CHARGER ) )
		{
			if ( !IsGhost() )
			{
				PZSpawnMusic pzMusic(ZOMBIE_CHARGER);
				ForEachSurvivor(pzMusic);
				Vocalize("ChargerZombie.Alert");

			}
		}
		else if ( IsA( ZOMBIE_SPITTER ) )
		{
			if ( !IsGhost() )
			{
				PZSpawnMusic pzMusic(ZOMBIE_SPITTER);
				ForEachSurvivor(pzMusic);
				Vocalize("SpitterZombie.Alert");
			}
		}
		else if ( IsA( ZOMBIE_TANK ) )
		{
			if ( !TheZombieManager->IsReplacingTank() )
			{
				// start the Tank music for player-controlled Tanks. AI Tanks will start it when they actually attack
				if ( MyNextBotPointer() == NULL )
				{
					BossAttackMusic music;			
					ForEachTerrorPlayer( music );
				}

				IGameEvent *event = gameeventmanager->CreateEvent( "tank_spawn" );
				if ( event )
				{
					event->SetInt( "userid", GetUserID() );
					event->SetInt( "tankid", entindex() );
					gameeventmanager->FireEvent( event );
				}
			}
		}
	}
	else
	{
		// reset zombie "played as class" timers
		ResetClassSpawnSystem();	
		m_timeOfDeath = 0.0f;
	}

	// We need to bloat the absbox to encompass all the hitboxes
	CollisionProp()->SetSurroundingBoundsType( USE_ROTATION_EXPANDED_SEQUENCE_BOUNDS, NULL, NULL );

	// kill any flames on us
	Extinguish();

	if ( m_customAbility.Get() )
		UTIL_Remove( m_customAbility.Get() );
	m_customAbility.GetForModify() = CBaseAbility::CreateForPlayer( this );

	if ( m_bBeingRelocated )
	{
		if( GetCustomAbility() && m_flRelocatedAbilityTime >= 0.f )
		{
			GetCustomAbility()->StartActivationTimer( m_flRelocatedAbilityTime, m_flRelocatedAbilityDuration );
		}
	}

	m_hasDoneOnLeavingCheckpoint = false;


	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		m_flFlashLightResetTimer = gpGlobals->curtime + 0.5f;
	}
	else
	{
		FlashlightTurnOn();
	}

	if ( m_spawnArea && GetTeamNumber() == TEAM_SURVIVOR )
	{
		// Survivors always want their flashlights on
		if ( m_spawnArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			bool isMissionStartCheckpoint = false;
			const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( m_spawnArea->GetCenter() );
			if ( checkpoint )
			{
				if ( !checkpoint->IsOutwardFacing() )
				{
					if ( TheDirector->IsMissionStartMap() )
					{
						isMissionStartCheckpoint = true;
					}
				}
			}

			if ( isMissionStartCheckpoint )
			{
				if ( !m_missionStartMusicPlayed )
				{
					// 2 x spawn hackery
					m_missionStartMusicPlayed = true;	

					// start mission music
					if( !CTerrorGameRules::IsSurvivalMode() )
						GetMusic()->OnMissionStart();
				}
			}
			else
			{
				// start checkpoint music
				if ( !TheTerrorNavMesh()->GetLastCheckpoint() )
				{
					if( !CTerrorGameRules::IsSurvivalMode() )
						GetMusic()->OnFinaleCheckpointReached();
				}
				else
				{
					if( !CTerrorGameRules::IsSurvivalMode() )
						GetMusic()->OnCheckpointReached();
				}
			}
		}
	
	}

	// music intro for survival
	if ( GetTeamNumber() == TEAM_SURVIVOR  && CTerrorGameRules::IsSurvivalMode() )
	{
		GetMusic()->OnEnterSurvival();
	}

	m_queuedPounceHunter = NULL;
	m_queuedPounceTime = 0.0f;
	SetPounceVictim( NULL );
	SetPounceAttacker( NULL );
	m_isAttemptingToPounce = false;
	m_knockdownTimer.Invalidate();
	m_knockdownReason = KNOCKDOWN_NONE;
	m_pounceDamageTimer.Invalidate();
	m_rideDamageTimer.Invalidate();
	m_jockeyStaggerValues.Zero();

	m_bBeingRelocated = false;

	m_bHasReportedStuck = false;

	m_bEnableLedgeHang = true;

	if ( !m_isDoingRestoreNow )
	{
		// In a transition, we don't have our real data to check against yet.  Like mission and team spawned on.  
		CheckForFirstSpawn();
	}
	else
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Not checking for first spawn, because we are in transition.\n", GetPlayerName(), GetUserID() ) );
	}

	StopTrackedSound( "Player.Heartbeat" );

	m_vocalizer->OnSpawn();

	// Compute animation state once, so we have a valid sequence to send to clients
	m_angEyeAngles = EyeAngles();
	m_PlayerAnimState->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] );

	// optimization for testing bullet type in OnTakeDamageInternal()
	minigunBulletType = GetAmmoDef()->Index( AMMO_TYPE_MINIGUN );

	m_isFallingBoomer = false;

	m_propagateSoundTimer.Invalidate();

	UTIL_LogPrintf( "%s spawned as a %s\n", GetPlayerName(), GetTeamNumber() == TEAM_ZOMBIE ? GetClassString() : SurvivorCharacterName( m_survivorCharacter ) );

	TheTerrorNavMesh()->OnPlayerSpawned( this );

	// THIS SHOULD BE THE LAST THING WE DO - WHEN THE EVENT FIRES, WE WANT TO HAVE FINISHED SPAWNING!
	if ( !IsGhost() )
	{
		MEM_ALLOC_CREDIT();
		IGameEvent *event = gameeventmanager->CreateEvent( "player_spawn" );
		if ( event )
		{
			event->SetInt("userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( IsA( ZOMBIE_TANK ) )
		{
			m_tankHintTimer.Start( 0.5f );
		}
	}

	// We may have been rescued from a survivor closet
	if ( CTerrorGameRules::IsVersusMode() )
	{
		TerrorGameRules()->RecomputeTeamScores( false );
	}

	// Reset the initial-scenario vocalization state
	if ( m_vocalizer )
	{		
		m_vocalizer->SetHasSaidScenarioJoin( false );
	}
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_Spawn, { this }, original );
}

//---------------------------------------------------------
void CTerrorPlayer::ApplyHealthModifications( void )
{
	if ( GetTeamNumber() == TEAM_SURVIVOR && TheDirector->GetChallengeMode()->TempHealthOnly() )
	{
		// Get current health and convert it to temp health
		SetHealthBuffer( m_iHealth );
		SetHealth( 1 );
		SetIsGoingToDie( true );
	}
}

//---------------------------------------------------------
// Combines a couple of calls that always appear together
// so that we can write more compact code.
//---------------------------------------------------------
bool CTerrorPlayer::IsCustomAbilityReadyToFire() const
{
	return GetCustomAbility() != NULL && GetCustomAbility()->IsAbilityReadyToFire();
}
bool CTerrorPlayer::IsCustomAbilityActive() const
{
	return GetCustomAbility() != NULL && GetCustomAbility()->IsActive();
}

bool CTerrorPlayer::IsClassOverLimit( int zombieType )
{
	if ( !IsSpecialType( zombieType ) )
	{
		return false;
	}

	static ConVar *limitConvars[] =
	{
		&z_versus_smoker_limit,
		&z_versus_boomer_limit,
		&z_versus_hunter_limit,
		&z_versus_spitter_limit,
		&z_versus_jockey_limit,
		&z_versus_charger_limit,
	};

	COMPILE_TIME_ASSERT( ARRAYSIZE(limitConvars) == NUM_SPECIAL_ZOMBIES );

	int iClass = SpecialTypeToIndex( zombieType );
	if ( !limitConvars[iClass] )
	{
		return false;
	}

	ZombieCounter counter;
	counter.m_bIncludeDeadPlayers = true;
	ForEachPlayerZombie( counter );

	if ( counter.m_specialsCounts[iClass] >= limitConvars[iClass]->GetInt() )
	{
		return true;
	}


	const auto &bIsDominator = g_ZoneServer.Dominators;
	COMPILE_TIME_ASSERT( ARRAYSIZE( bIsDominator ) == NUM_SPECIAL_ZOMBIES );

	if ( !bIsDominator[iClass] )
	{
		return false;
	}

	int nDominators = 0;
	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		if ( bIsDominator[i] )
		{
			nDominators += counter.m_specialsAliveCounts[i];
		}
	}

	return ( nDominators >= 3 );
}

inline int CTerrorPlayer::FindLeastPlayedZombieClass( bool bRespectClassLimits )
{
	int iLeastPlayedClass = ZOMBIE_HUNTER;
	int iTimesPlayed = 99999;

	int iRandom = TheDirector->GetInfectedFirstSlot()-1;

	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		int iMaxClass = (i+iRandom) % LAST_SPECIAL_ZOMBIE;
		int iIndex = iMaxClass + FIRST_SPECIAL_ZOMBIE;

		int iSpawnCount = GetClassSpawnCount( (ZombieClassType)iIndex );

		if ( iSpawnCount < iTimesPlayed )
		{
			if ( bRespectClassLimits == true && IsClassOverLimit( (ZombieClassType)iIndex ) == true )
				continue;

			iLeastPlayedClass = iIndex;
			iTimesPlayed = iSpawnCount;
		}
	}

	return iLeastPlayedClass;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CheckForFirstSpawn( void )
{
	int missionID = TheDirector->GetMissionRunID();
	if ( missionID == m_missionIDSpawnedOn )
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Not our first spawn in this mission.\n", GetPlayerName(), GetUserID() ) );

	if ( missionID != m_missionIDSpawnedOn )
	{
		// This is the first time we have spawned this mission.
		m_missionIDSpawnedOn = missionID;
		m_teamSpawnedOn = GetTeamNumber();
		OnFirstSpawnForMission();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::GiveDefaultItems( void )
{
	VPROF( "CTerrorPlayer::GiveDefaultItems" );
	if ( IsOnASurvivorTeam() )
	{
		if ( TheDirector->GetChallengeMode()->GiveDefaultItems( this ) )
			return;

		GiveNamedItem( "weapon_pistol" );		

		if ( ( CTerrorGameRules::IsSurvivalMode() || CTerrorGameRules::IsScavengeMode() ) && !m_bBeingRevivedByDefibrillator )
		{
			GiveNamedItem( "weapon_pistol" );
			GiveNamedItem( "first_aid_kit" );
			GiveNamedItem( "pain_pills" );
		}

		RemoveAllAmmo();
		GiveAmmo( GetAmmoDef()->MaxCarry( GetAmmoDef()->Index(AMMO_TYPE_PISTOL), this ), AMMO_TYPE_PISTOL );
		GiveAmmo( GetAmmoDef()->MaxCarry( GetAmmoDef()->Index(AMMO_TYPE_PISTOL_MAGNUM), this ), AMMO_TYPE_PISTOL_MAGNUM );
	}
}


//--------------------------------------------------------------------------------------------------------
float FindLineOfScrimmage( float targetFlow, bool interpolate, Vector *pos, QAngle *angles )
{
	if ( !TheEscapeRoute() )
		return 0.0f;

	TerrorNavArea::FlowType flowType = (interpolate) ? TerrorNavArea::INCREASING_AWAY_FROM_START : TerrorNavArea::INCREASING_TOWARD_GOAL;

	const float MaxBackup = 360.0f; // back up 10 yards to find a spot on the ground
	float flow = targetFlow;
	while ( flow > targetFlow - MaxBackup )
	{
		flow = TheEscapeRoute()->GetPositionFromFlow( flow, interpolate, pos, flowType );
		if ( !interpolate )
			break;

		trace_t trace;
		CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
		UTIL_TraceLine( *pos + Vector( 0, 0, 32 ), *pos + Vector( 0, 0, -64 ), MASK_SURVIVORSOLID, &filter, &trace );
		if ( trace.startsolid || trace.fraction < 1.0f )
		{
			break;
		}

		flow -= 25.0f;
	}

	Vector prevPos;
	for ( float dist = 200; dist < 2000; dist += 100 )
	{
		TheEscapeRoute()->GetPositionFromFlow( flow - dist, interpolate, &prevPos, flowType );
		if ( !prevPos.IsZero() && prevPos.DistToSqr(*pos) > 0.0f )
		{
			break;
		}
	}

	if ( pos->IsZero() || prevPos.IsZero() )
	{
		return 0.0f;
	}

	Vector forward( *pos - prevPos );
	VectorAngles( forward, *angles );

	return flow;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetLineOfScrimmageFlow( void ) const
{
	return (m_scrimmageType == SCRIMMAGE_LINE) ? m_lineOfScrimmageFlow : -1;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetRearLineOfScrimmageFlow( void ) const
{
	return (m_scrimmageType == SCRIMMAGE_LINE) ? m_rearLineOfScrimmageFlow : -1;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateYardLines( float survivorFlow )
{
	if ( !TheEscapeRoute() )
	{
		for ( int i=0; i<NUM_YARD_LINES; ++i )
		{
			m_yardLinePos.Set( i, vec3_origin );
			m_yardLineAngles.Set( i, vec3_angle );
		}

		return;
	}

	float lastFlow = m_lineOfScrimmageFlow;	// scrimmage is in INCREASING_TOWARD_GOAL, and we want INCREASING_AWAY_FROM_START
	int pathIndex = TheEscapeRoute()->GetPathIndexFromFlow( lastFlow, TerrorNavArea::INCREASING_TOWARD_GOAL );
	lastFlow = TheEscapeRoute()->GetFlowFromPathIndex( pathIndex, TerrorNavArea::INCREASING_AWAY_FROM_START );

	if ( m_scrimmageType == SCRIMMAGE_LINE )
	{
		// Find us some yard lines also
		for ( int i=0; i<NUM_YARD_LINES; ++i )
		{
			float yardLineFlow = lastFlow - 360;
			if ( yardLineFlow < survivorFlow )
			{
				m_yardLinePos.Set( i, vec3_origin );
				m_yardLineAngles.Set( i, vec3_angle );
			}
			else
			{
				Vector pos;
				QAngle angles;
				float actualFlow = FindLineOfScrimmage( yardLineFlow, true, &pos, &angles );
				if ( actualFlow > 0.0f )
				{
					m_yardLinePos.Set( i, pos );
					m_yardLineAngles.Set( i, angles );
					lastFlow = actualFlow;
				}
				else
				{
					m_yardLinePos.Set( i, vec3_origin );
					m_yardLineAngles.Set( i, vec3_angle );
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::FindPotentialLineOfScrimmage( bool inFrontOfSurvivors, float targetFlow, float *actualFlow, Vector *pos, QAngle *angles )
{
	// We need an escape route, and to be a PZ
	if ( GetTeamNumber() != TEAM_ZOMBIE || !TheEscapeRoute() )
	{
		return false;
	}

	// Timer-based in the finale
	if ( targetFlow <= 0.0f && TheDirector->IsFinale() )
	{
		return false;
	}

	// repositioning an existing scrimmage line
	if ( targetFlow > 0.0f )
	{
		// Pull the line of scrimmage back from the finale
		TerrorNavArea *scrimmageArea = TheEscapeRoute()->GetAreaFromFlow( targetFlow, TerrorNavArea::INCREASING_TOWARD_GOAL );
		while ( scrimmageArea && scrimmageArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			targetFlow -= 25.0f;
			scrimmageArea = TheEscapeRoute()->GetAreaFromFlow( targetFlow, TerrorNavArea::INCREASING_TOWARD_GOAL );
		}

		Vector scrimmagePos;
		QAngle scrimmageAngles;
		float scrimmageFlow = FindLineOfScrimmage( targetFlow, false, &scrimmagePos, &scrimmageAngles );
		if ( scrimmageFlow > 0.0f )
		{
			*actualFlow = scrimmageFlow;
			*pos = scrimmagePos;
			*angles = scrimmageAngles;
			return true;
		}

		return false;
	}

	float lineOfScrimmageDistance = GetLineOfScrimmageDistance();

	HighestFlowDistance highFlow;
	HighestFlowDistance highFlowOutsideCheckpoint( TEAM_SURVIVOR, HighestFlowDistance::IGNORE_IN_EXIT_CHECKPOINT );
	ForEachTerrorPlayer( highFlow );
	ForEachTerrorPlayer( highFlowOutsideCheckpoint );
	bool isSurvivorInCheckpoint = highFlowOutsideCheckpoint.m_player != highFlow.m_player;
	if ( isSurvivorInCheckpoint )
	{
		return false;	// timer-based while survivors are in the checkpoint
	}

	CTerrorPlayer *targetPlayer = highFlow.m_player;
	if ( !inFrontOfSurvivors )
	{
		targetPlayer = TheDirector->GetTacticalServices()->GetLowestFlowSurvivor();
		if ( !targetPlayer )
		{
			targetPlayer = highFlow.m_player;
		}
	}

	// No survivors yet, so just use the base distance
	if ( !targetPlayer )
	{
		if ( !inFrontOfSurvivors )
			return false;

		Vector scrimmagePos;
		QAngle scrimmageAngles;
		float scrimmageFlow = FindLineOfScrimmage( lineOfScrimmageDistance, false, &scrimmagePos, &scrimmageAngles );
		if ( scrimmageFlow > 0.0f )
		{
			*actualFlow = scrimmageFlow;
			*pos = scrimmagePos;
			*angles = scrimmageAngles;
			return true;
		}

		return false;
	}

	float survivorFlow = targetPlayer->GetFlowDistance();
	targetFlow = (inFrontOfSurvivors) ? survivorFlow + lineOfScrimmageDistance : survivorFlow - lineOfScrimmageDistance;
	targetFlow = MAX( 0, targetFlow );

	// Pull the line of scrimmage back from the finale
	TerrorNavArea *scrimmageArea = TheEscapeRoute()->GetAreaFromFlow( targetFlow, TerrorNavArea::INCREASING_TOWARD_GOAL );
	while ( scrimmageArea && scrimmageArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
	{
		targetFlow -= 25.0f;
		scrimmageArea = TheEscapeRoute()->GetAreaFromFlow( targetFlow, TerrorNavArea::INCREASING_TOWARD_GOAL );
	}

	// Pull the line of scrimmage back from the exit checkpoint
	float highestFlow = TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance();
	if ( targetFlow > highestFlow - ZombieGhostLineOfScrimmageSafety.GetFloat() )
	{
		targetFlow = highestFlow - ZombieGhostLineOfScrimmageSafety.GetFloat();
	}

	// don't let the front scrimmage line go behind the survivors
	if ( inFrontOfSurvivors && survivorFlow > targetFlow )
		return false;

	// don't let the rear scrimmage line go in front of the survivors
	if ( !inFrontOfSurvivors && survivorFlow < targetFlow )
		return false;

	Vector scrimmagePos;
	QAngle scrimmageAngles;
	float scrimmageFlow = FindLineOfScrimmage( targetFlow, false, &scrimmagePos, &scrimmageAngles );
	if ( scrimmageFlow > 0.0f )
	{
		*actualFlow = scrimmageFlow;
		*pos = scrimmagePos;
		*angles = scrimmageAngles;
		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
Vector CTerrorPlayer::GetSurvivorFlowCenter( void )
{
	HighestFlowDistance highFlow;
	LowestFlowDistance lowFlow;
	ForEachTerrorPlayer( highFlow );
	ForEachTerrorPlayer( lowFlow );

	if ( !highFlow.m_player || !lowFlow.m_player )
	{
		Vector pos( vec3_origin );
		GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &pos );
		return pos;
	}
	else
	{
		return ( ( highFlow.m_player->WorldSpaceCenter() + lowFlow.m_player->WorldSpaceCenter() ) * 0.5f );
	}
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetLineOfScrimmageDistance()
{
	float distance = TheDirector->IsTempoRelaxing() ? ZombieGhostLineOfScrimmageFar.GetFloat() : ZombieGhostLineOfScrimmageNear.GetFloat();

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return distance;
	}

	if ( TheDirector->IsTankInPlay() )
	{
		distance += ZombieGhostLineOfScrimmageThreatBonus.GetFloat();
	}

	if ( TheDirector->IsWitchInPlay() )
	{
		distance += 0.5f*ZombieGhostLineOfScrimmageThreatBonus.GetFloat();
	}

	return distance;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResizeScrimmageSphere( void )
{
	m_scrimmageType = SCRIMMAGE_SPHERE;
	Vector newCenter = GetSurvivorFlowCenter();

	// See how far this has moved since our last update.
	float dist = newCenter.DistTo( m_scrimmageSphereCenter );
//	DevMsg( "Our scrimmage sphere center has moved. %.3f\n", dist );

	// calc a bonus to help out if the survivors haven't been able to move.
	if ( dist > ZombieGhostLOSExpectedProgress.GetFloat() )
	{
		dist = 0;
	}
	else
	{
		dist = ZombieGhostLOSExpectedProgress.GetFloat() - dist;
	}

	m_scrimmageSphereCenter = GetSurvivorFlowCenter();
	m_scrimmageSphereInitialRadius = dist + GetLineOfScrimmageDistance();
	m_scrimmageStartTime = gpGlobals->curtime - State_ElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
ScrimmageType CTerrorPlayer::GetScrimmageType( void ) const
{
	return m_scrimmageType;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateLineOfScrimmage( float targetFlow, float lowTargetFlow )
{
	// don't re-calc sphere from nav changing
	if ( m_scrimmageType == SCRIMMAGE_SPHERE && ( targetFlow >= 0.0f || lowTargetFlow >= 0.0f ) )
		return;

	m_survivorsCrossedLineOfScrimmage = false;
	m_ghostSawSurvivorsOutsideFinaleArea = false;

	if ( ZombieScrimmageSphere.GetBool() )
	{
		if ( GetTeamNumber() != TEAM_ZOMBIE || !TheEscapeRoute() )
		{
			m_lineOfScrimmageFlow = 0.0f;
			m_initialLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmageFlow = 0.0f;
			m_initialRearLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmagePos = vec3_origin;
			m_rearLineOfScrimmageAngle = vec3_angle;
			m_scrimmageType = SCRIMMAGE_TIMER;
			return;
		}

		// Timer-based in the finale
		if ( TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() )
		{
			m_lineOfScrimmageFlow = 0.0f;
			m_initialLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmageFlow = 0.0f;
			m_initialRearLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmagePos = vec3_origin;
			m_rearLineOfScrimmageAngle = vec3_angle;
			m_scrimmageType = SCRIMMAGE_TIMER;
			return;
		}

		ResizeScrimmageSphere();
		return;
	}

	m_lineOfScrimmageTimer.Start( ZombieScrimmageCreepDelay.GetFloat() );

	float frontFlow;
	Vector frontPos;
	QAngle frontAngles;
	if ( FindPotentialLineOfScrimmage( true, targetFlow, &frontFlow, &frontPos, &frontAngles ) )
	{
		m_scrimmageType = SCRIMMAGE_LINE;
		m_lineOfScrimmageFlow = frontFlow;
		m_initialLineOfScrimmageFlow = frontFlow;
		m_lineOfScrimmagePos = frontPos;
		m_lineOfScrimmageAngle = frontAngles;
		UTIL_LogPrintf( "UpdateLineOfScrimmage: %s has a front line of scrimmage of %f flow (wanted %f flow)\n", GetPlayerName(), m_lineOfScrimmageFlow, targetFlow );

		float rearFlow;
		Vector rearPos;
		QAngle rearAngles;
		if ( FindPotentialLineOfScrimmage( false, lowTargetFlow, &rearFlow, &rearPos, &rearAngles ) )
		{
			m_rearLineOfScrimmageFlow = rearFlow;
			m_initialRearLineOfScrimmageFlow = rearFlow;
			m_rearLineOfScrimmagePos = rearPos;
			m_rearLineOfScrimmageAngle = rearAngles;
		}
		else
		{
			m_rearLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmagePos = vec3_origin;
			m_rearLineOfScrimmageAngle = vec3_angle;
		}
		UTIL_LogPrintf( "UpdateLineOfScrimmage: %s has a rear line of scrimmage of %f flow (wanted %f flow)\n", GetPlayerName(), m_rearLineOfScrimmageFlow, lowTargetFlow );
	}
	else
	{
		if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			UTIL_LogPrintf( "UpdateLineOfScrimmage: %s gets timer\n", GetPlayerName() );
		}
		m_lineOfScrimmageFlow = 0.0f;
		m_initialLineOfScrimmageFlow = 0.0f;
		m_rearLineOfScrimmageFlow = 0.0f;
		m_initialRearLineOfScrimmageFlow = 0.0f;
		m_rearLineOfScrimmagePos = vec3_origin;
		m_rearLineOfScrimmageAngle = vec3_angle;
		m_scrimmageType = SCRIMMAGE_TIMER;
	}

	if ( GetTeamNumber() != TEAM_ZOMBIE || !TheEscapeRoute() )
	{
		if ( GetTeamNumber() != TEAM_ZOMBIE )
		{
			UTIL_LogPrintf( "UpdateLineOfScrimmage: %s is non-zombie and gets timer\n", GetPlayerName() );
		}
		else
		{
			UTIL_LogPrintf( "UpdateLineOfScrimmage: %s has no escape route and gets timer\n", GetPlayerName() );
		}
		m_lineOfScrimmageFlow = 0.0f;
		m_initialLineOfScrimmageFlow = 0.0f;
		m_rearLineOfScrimmageFlow = 0.0f;
		m_initialRearLineOfScrimmageFlow = 0.0f;
		m_rearLineOfScrimmagePos = vec3_origin;
		m_rearLineOfScrimmageAngle = vec3_angle;
		m_scrimmageType = SCRIMMAGE_TIMER;
	}

	if ( GetTeamNumber() == TEAM_ZOMBIE && !TheDirector->IsFinale() )
	{
		SurvivorsInFinaleScan inFinaleArea;
		if ( ForEachTerrorPlayer( inFinaleArea ) && !inFinaleArea.m_isTeamEmpty )
		{
			UTIL_LogPrintf( "UpdateLineOfScrimmage: %s saw all survivors in the finale area - waiting for finale to start\n", GetPlayerName() );
			m_ghostSawSurvivorsOutsideFinaleArea = false;
		}
		else
		{
			m_ghostSawSurvivorsOutsideFinaleArea = true;
		}
	}

	UpdateYardLines( m_lineOfScrimmageFlow );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CleanupPlayerState( void )
{
	m_shoveTimes.RemoveAll();
	m_iQueuedStaggerType = -1;

	m_vomitStart = 0.0f;
	m_vomitFadeStart = 0.0f;

	m_bashedStart = 0.0f;

	m_salivaStart = 0.0f;

	ClearUseEntity();
	SetPushEntity( NULL );

	// make sure we stop burning
	Extinguish();

	OnPounceEnded();
	OnCarryEnded( true, false, true );
	OnPummelEnded();
	OnRideEnded();

	if ( GetQueuedPummelVictim() )
	{
		GetQueuedPummelVictim()->SetMoveType( MOVETYPE_WALK );
		GetQueuedPummelVictim()->SetParent( NULL );
	}
	
	// Release anyone I'm holding, or who is holding me.
	if ( GetTongueVictim() )
	{
		AbilityDebug( GetTongueVictim(), "Tongue letting go on death." );
	}
	ReleaseTongueVictim();
	if ( m_tongueOwner.Get() )
	{
		m_tongueOwner.Get()->ReleaseTongueVictim();
	}

	RemoveFlag( FL_FROZEN );

	m_itTimer.Invalidate();

	if ( m_bAdrenalineActive )
	{
		OnAdrenalineEnd();
	}
	
	m_isGoingToDie = false;
	m_isIncapacitated = false;
	m_incapacitatedCause = NULL;
	m_incapacitatedTimer.Invalidate();
	m_isCalm = false;
	m_calmInhibit.Invalidate();
	m_stunTimer.Invalidate();
	m_airMovementRestricted = false;
	m_shoveForce.Init();

	m_heroismTimer.Invalidate();

	m_isHangingFromLedge = false;
	ResetLightingOrigin();
	m_isFallingFromLedge = false;
	m_isHangingFromTongue = false;
	m_reachedTongueOwner = false;
	m_isProneTongueDrag = false;
	m_hangTimer.Invalidate();
	m_canLetGoOfLedge = false;

	m_bSpecialFirmAttach = false;
	m_jockeyRotatedDesire = false;

	m_downAndBeatenTimer.Invalidate();
	m_bleedingOutActive = false;
	m_ghostOkForFinaleWave = false;

	if ( m_reviveTarget.Get() != NULL )
	{
		m_reviveTarget.Get()->DoAnimationEvent( PLAYERANIMEVENT_REVIVE_CANCEL );
		m_reviveTarget.Get()->StopBeingRevived( STOP_REVIVING_SOUND );
	}
	m_reviveTarget.Set( NULL );

	if ( m_reviveOwner.Get() != NULL )
	{
		m_reviveOwner.Get()->StopRevivingSomeone( STOP_REVIVING_SOUND );
	}
	m_reviveOwner.Set( NULL );

	m_bEnableLedgeHang = true;

	StopUseActions();

	EmitSound( "Player.StopVoice" );
	EmitSound( "Player.StopItem" );
	EmitSound( "Player.StopBody" );

	StopTrackedSound( "BoomerZombie.Gurgle" );
	StopTrackedSound( "Player.Fall" );
	StopTrackedSound( "Player.Heartbeat" );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Clean up sounds, etc here (catches death, team switch, etc)
 */
void CTerrorPlayer::OnLeaveActiveState( void )
{
	CleanupPlayerState();

	// we only want to update out line of scrimmage once
	if( State_Get() == STATE_ACTIVE )
	{
		UpdateLineOfScrimmage();
	}

	// Pick a new PZ class to spawn as if we desire random spawning
	float percent = RandomFloat( 0.0f, 100.0f );
	if ( percent < 50.0f )
	{
		m_randomizedClass = ZOMBIE_HUNTER;
	}
	else if ( percent < 75.0f )
	{
		m_randomizedClass = ZOMBIE_SMOKER;
	}
	else
	{
		m_randomizedClass = ZOMBIE_BOOMER;
	}

	CBaseAbility *ability = m_customAbility.Get();
	if ( ability )
	{
		ability->OnOwnerLeaveActiveState();
		m_customAbility.GetForModify() = NULL;
	}

	if ( m_nextGhostMaterializationTime == 0.0f )
	{
		m_nextGhostMaterializationTime = gpGlobals->curtime + TheDirector->GetTimeUntilNextGhostWave( 0.0f );
		m_currentGhostMaterializationTime = m_nextGhostMaterializationTime;
	}

	if ( gm_bChangingTeamFromZombie && GetTeamNumber() == TEAM_ZOMBIE )
	{
		TheDirector->OnZombieRemoved( this );
	}

	BaseClass::OnLeaveActiveState();
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::Weapon_CanUse( CBaseCombatWeapon *pBaseWeapon )
{
	auto original = [&]() -> bool
	{
	CWeaponCSBase *pWeapon = dynamic_cast< CWeaponCSBase* >( pBaseWeapon );

	if ( pWeapon )
	{
		if ( !CanUseWeapon( pWeapon->GetWeaponID() ) )
			return false;

		UseType useType = GetUseTypeForWeapon( this, pWeapon->GetWeaponID(), pWeapon->m_iClip1, pWeapon->GetExtraAmmoCount(), NULL, pWeapon->IsWeaponUpgraded() );
		if ( useType == USE_DUPLICATE )
		{
			return false;
		}
	}

	// Players cannot use other weapons when using an active chainsaw
	if ( GetActiveTerrorWeapon() && GetActiveTerrorWeapon()->GetWeaponID() == WEAPON_CHAINSAW )
	{
		CChainsaw *pChainsaw = dynamic_cast<CChainsaw *>( GetActiveTerrorWeapon() );
		if ( pChainsaw->IsAttackActive() )
		{
			return false;
		}
	}

	return true;
	};
	ServerHooks::CEntityEvent event{ this, pBaseWeapon };
	return g_ServerGamePoints.m_Entities.m_WeaponCanUse.Invoke( original, event ) != 0;
}

const char *GetResponseRulesNameFromEntity( CBaseEntity *pEntity )
{
	if ( pEntity )
	{
		IResponseRulesWeaponSource *pSource = dynamic_cast< IResponseRulesWeaponSource * >( pEntity );
		if ( pSource )
		{
			return pSource->GetResponseRulesWeaponName();
		}
	}	

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnWeaponPickedUp( CBaseCombatWeapon *pWeapon )
{
	if ( State_ElapsedTime() < 1.0f )
	{
		// Don't fire response when transitioning
		return;
	}

	CTerrorPlayer *donor = ToTerrorPlayer( pWeapon->GetDroppingPlayer() );
	const char *concept = "PlayerPickup";
	char modifiers[256] = "";

	if ( donor )
	{
		V_strncat( modifiers, "ItemDonor:", sizeof( modifiers ) );
		V_strncat( modifiers, SurvivorCharacterName( donor->GetCharacter() ), sizeof( modifiers ) );
		V_strncat( modifiers, ",", sizeof( modifiers ) );
	}

	V_strncat( modifiers, "ItemPickedUp:", sizeof( modifiers ) );

	CTerrorWeapon *pTerrorWeapon = ToTerrorWeapon( pWeapon );
	if ( !pTerrorWeapon )
		return;

	V_strncat( modifiers, pTerrorWeapon->GetResponseRulesWeaponName(), sizeof( modifiers ) );
	
	CSWeaponType weaponType = pTerrorWeapon->GetWeaponType();
	const char *pszTypeString = s_weaponTypeInfo->GetNameByToken( weaponType );
	if ( pszTypeString )
	{
		V_strncat( modifiers, ",ItemType:", sizeof(modifiers) );
		V_strncat( modifiers, pszTypeString, sizeof(modifiers) );
	}

	if ( pTerrorWeapon->GetWeaponID() == WEAPON_PISTOL )
	{
		if ( !pTerrorWeapon->IsDualWielding() )
		{
			// Don't fire response for picking up your initial pistol
			return;
		}
	}

	SpeakIfAllowed( concept, SPEECH_PRIORITY_UNINTERRUPTABLE, modifiers );

	TheDirector->GetItemManager()->RemoveItemFromScavengeCache( pWeapon );

	// Based on external playtests with the 360, rumbling when a player acquires an item
	// is a welcome reinforcement that an item was acquired or exchanged. (sjb)
	RumbleEffect( RUMBLE_L4D_STINGER_SMALL, 0, RUMBLE_FLAG_RESTART );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnAmmoPickedUp( void )
{
	SpeakIfAllowed( "PlayerPickup", SPEECH_PRIORITY_UNINTERRUPTABLE, "ItemPickedUp:Ammo" );

	EmitSound( "BaseCombatCharacter.AmmoPickup" );

	IGameEvent * event = gameeventmanager->CreateEvent( "ammo_pickup" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptGivePrimaryAmmo( int nCount )
{
	CTerrorWeapon *pPrimaryWeapon = assert_cast< CTerrorWeapon * >( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
	if ( pPrimaryWeapon ) 
	{
		int iPrimaryAmmoType = pPrimaryWeapon->GetPrimaryAmmoType();
		BaseClass::GiveAmmo( nCount, iPrimaryAmmoType );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Weapon_Equip( CBaseCombatWeapon *pWeapon )
{
	auto original = [&]() -> void
	{
	if ( !IsAlive() )
	{
		return;
	}

	CTerrorWeapon *pCSWeapon = assert_cast< CTerrorWeapon* >( pWeapon );
	int iSlot = pCSWeapon->GetSlot();

	// Drop any item already in this slot
	CBaseCombatWeapon *pDropWeapon = Weapon_GetSlot( iSlot );
	if ( pDropWeapon )
	{
		CSWeaponDrop( pDropWeapon, false, true );
	}

	pCSWeapon->SetSolidFlags( FSOLID_NOT_SOLID );
	pCSWeapon->SetOwnerEntity( this );

	CBasePlayer::Weapon_Equip( pWeapon );

	if ( pWeapon->GetOwner() == this && !pWeapon->IsMarkedForDeletion() )
	{
		OnWeaponPickedUp( pWeapon );
	}

	// A bit of a hammer here, but there are cases where we pick up primary weapons and don't get
	// it equipped
	if ( iSlot == WEAPON_SLOT_PRIMARY || iSlot == WEAPON_SLOT_SECONDARY )
	{
		Weapon_Switch( pWeapon );
	}
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_WeaponEquip, { this, pWeapon }, original );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget /* = NULL */, const Vector *pVelocity /* = NULL */ )
{
	auto original = [&]() -> void
	{
	BaseClass::Weapon_Drop( pWeapon, pvecTarget, pVelocity );

	IGameEvent *event = gameeventmanager->CreateEvent( "weapon_drop" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );

		if ( pWeapon )
		{
			const char *weaponName = pWeapon->GetClassname();
			if ( StringHasPrefix( weaponName, "weapon_" ) )
			{
				weaponName += 7;
			}
			event->SetString( "item", weaponName );
			event->SetInt( "propid", pWeapon->entindex() );
		}
		gameeventmanager->FireEvent( event );
	}
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_WeaponDrop, { this, pWeapon }, original );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnGivenWeapon( CTerrorWeapon *weapon )
{
	Weapon_Switch( weapon );

	SpeakIfAllowed( "PlayerGivenItem", SPEECH_PRIORITY_NORMAL );
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::BumpWeapon( CBaseCombatWeapon *pBaseWeapon )
{
	MEM_ALLOC_CREDIT();
	CTerrorWeapon *pWeapon = assert_cast< CTerrorWeapon* >( pBaseWeapon );
	if ( !pWeapon )
	{
		Assert( !pWeapon );
		pBaseWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
		pBaseWeapon->AddEffects( EF_NODRAW );
		Weapon_Equip( pBaseWeapon );
		return true;
	}

	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();

	// Can I have this weapon type?
	if ( pOwner || !Weapon_CanUse( pWeapon ) || !g_pGameRules->CanHavePlayerItem( this, pWeapon ) )
	{
		extern int gEvilImpulse101;
		if ( gEvilImpulse101 )
		{
			UTIL_Remove( pWeapon );
		}
		return false;
	}

	CTerrorGun *gun = ToTerrorGun(pWeapon);
	if ( gun && gun->CanBeDualWielded() )
	{
		CTerrorGun *heldGun = ToTerrorGun( GetCSWeapon( gun->GetWeaponID() ) );
		if ( heldGun )
		{
			if ( !heldGun->IsDualWielding() )
			{
				// we're holding one gun of a dual-wielding set.  try to complete the set.
				if ( !heldGun->EquipSecondWeapon() )
				{
					return false;
				}

				int iExtraAmmo = gun->GetExtraAmmoCount();
				if ( iExtraAmmo )
				{
					//Find out the index of the ammo
					int iAmmoIndex = gun->GetPrimaryAmmoType();

					if ( iAmmoIndex != -1 )
					{
						//Remove the extra ammo from the weapon
						gun->SetExtraAmmoCount(0);

						//Give it to the player
						SetAmmoCount( iExtraAmmo, iAmmoIndex );
					}
				}

				// let people know we got a new gun
				CTerrorPlayer *givingPlayer = ToTerrorPlayer( gun->GetDroppingPlayer() );
				if ( givingPlayer && givingPlayer != this && gun->GetDropTarget() == this )
				{
					IGameEvent *event = gameeventmanager->CreateEvent( "weapon_given" );
					if ( event )
					{
						event->SetInt("userid", GetUserID() );
						event->SetInt("giver", givingPlayer->GetUserID() );
						event->SetInt("weapon", gun->GetWeaponID() );
						event->SetInt("weaponentid", gun->entindex() );

						gameeventmanager->FireEvent( event );
					}
				}

				if ( gun->IsDualWielding() )
				{
					gun->RemoveSecondWeapon();
				}
				else
				{
					UTIL_Remove( gun );
				}
				return true;
			}
			else
			{
				// We're dual-wielding, and the new gun isn't.  Ignore it.
				if ( !gun->IsDualWielding() )
				{
					return false;
				}
			}
		}
	}
	
	// drop weapons when picking up others
	if ( Weapon_SlotOccupied( pWeapon ) )
	{
		DropWeaponInSlot( pWeapon->GetSlot() );
	}

	if ( !Weapon_SlotOccupied( pWeapon ) )
	{
		pWeapon->CheckRespawn();

		pWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
		pWeapon->AddEffects( EF_NODRAW );
		
		Weapon_Equip( pWeapon );

		int iExtraAmmo = pWeapon->GetExtraAmmoCount();

		bool bPickupGrenade = ( pWeapon->GetSlot() == WEAPON_SLOT_GRENADES );
		if ( iExtraAmmo && !bPickupGrenade )
		{
			//Find out the index of the ammo
			int iAmmoIndex = pWeapon->GetPrimaryAmmoType();

			if ( iAmmoIndex != -1 )
			{
				//Remove the extra ammo from the weapon
				pWeapon->SetExtraAmmoCount(0);

				//Give it to the player
				SetAmmoCount( iExtraAmmo, iAmmoIndex );
			}
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
		if ( event )
		{
			const char *weaponName = pWeapon->GetClassname();
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}
			event->SetInt( "userid", GetUserID() );
			event->SetString( "item", weaponName );
			gameeventmanager->FireEvent( event );
		}

		// let people know we got a new weapon
		CTerrorPlayer *givingPlayer = ToTerrorPlayer( pWeapon->GetDroppingPlayer() );
		if ( givingPlayer && givingPlayer != this && pWeapon->GetDropTarget() == this )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "weapon_given" );
			if ( event )
			{
				event->SetInt("userid", GetUserID() );
				event->SetInt("giver", givingPlayer->GetUserID() );
				event->SetInt("weapon", pWeapon->GetWeaponID() );
				event->SetInt("weaponentid", pWeapon->entindex() );

				gameeventmanager->FireEvent( event );
			}

			if( givingPlayer->GetLastKnownArea() && !((TerrorNavArea *)givingPlayer->GetLastKnownArea())->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
			{
				if( GetHealth() < givingPlayer->GetHealth() || (GetHealth() + GetHealthBuffer() < givingPlayer->GetHealth() + givingPlayer->GetHealthBuffer()) )
				{
					++givingPlayer->m_checkpointFirstAidShared;
				}
			}
		}

		if ( pWeapon->GetWeaponType() == WEAPONTYPE_GRENADE )
		{
			CBaseCSGrenade *grenade = dynamic_cast< CBaseCSGrenade * >(pWeapon);
			if ( grenade )
			{
				grenade->GiveDefaultAmmo();
			}
		}

		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::RestoreWeapons( void )
{
	if ( m_bBeingRevivedByDefibrillator )
		return;

	int lastAmmo = GetLastPrimaryWeaponAmmo();
	int respawnType = survivor_respawn_with_guns.GetInt();

	// 0 - spawn with just a pistol
	// 1 - downgrade primary to tier 1, secondary to pistol
	// 2 - keep primary, keep secondary

	if ( CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsSurvivalMode() )
	{
		// Start fresh each round
		respawnType = 0;
		lastAmmo = -1;
	}
	else if ( TheDirector->IsFirstMapInScenario() )
	{
		// In the first mission of every campaign, start them fresh
		respawnType = 0;
	}

	CSWeaponID secondaryWeaponID = GetLastSecondaryWeaponID();
	if ( respawnType == 2 )
	{
		// keep your weapon
		if ( secondaryWeaponID == WEAPON_PISTOL && GetLastHadElites() )
		{
			GiveNamedItem( "weapon_pistol" );
		}
		else if ( secondaryWeaponID != WEAPON_NONE )
		{
#ifdef DBGFLAG_ASSERT
			CBaseEntity *pGivenWeapon = 
#endif
				GiveNamedItem( WeaponIDToClassname( secondaryWeaponID ) );

			Assert( pGivenWeapon );
		}
	}
	// else we already gave them a pistol in GiveDefaultItems

	CSWeaponID weaponId = GetLastPrimaryWeaponID();
	if ( weaponId != WEAPON_NONE )
	{
		if ( respawnType == 1 )
		{
			// if the weapon is tier2, give them an appropriate tier 1 version
			CCSWeaponInfo *pInfo = GetWeaponInfo( weaponId );
			if ( pInfo )
			{
				if ( pInfo->GetWeaponTier() == WEAPON_TIER_TWO || weaponId == WEAPON_GRENADE_LAUNCHER )
				{
					CSWeaponType type = pInfo->GetWeaponType();

					// remap rifles and sniper rifles to SMG
					if ( type == WEAPONTYPE_RIFLE || type == WEAPONTYPE_SNIPER_RIFLE )
					{
						type = WEAPONTYPE_SUBMACHINEGUN;
					}

					if ( weaponId == WEAPON_GRENADE_LAUNCHER )
					{
						type = WEAPONTYPE_SHOTGUN;
					}

					// set weaponId to the id of a tier 1 weapon of the same type, if we can
					for ( int i = 1; i < FIRST_FAKE_WEAPON; i++ )
					{
						pInfo = GetWeaponInfo( (CSWeaponID)i );
						if ( pInfo == NULL )
							continue;

						// just give them the first one we find
						// FIXME - if this weapon is restricted, we'll have to give them the non restricted weapon
						// of that tier / type
						if ( pInfo->GetWeaponType() == type && pInfo->GetWeaponTier() == WEAPON_TIER_ONE )
						{
							weaponId = (CSWeaponID)i;
							lastAmmo = -1;
							break;
						}
					}
				}
			}
		}

		if ( respawnType != 0 )
		{
			// Give the player back his previous primary weapon with the same ammo
			CTerrorGun *pWeapon = assert_cast< CTerrorGun* >( GiveNamedItem( UTIL_VarArgs( "weapon_%s", WeaponIDToAlias( weaponId ) ) ) );
			if ( pWeapon && lastAmmo != -1 )
			{
				int ammoIndex = pWeapon->GetPrimaryAmmoType();
				if ( ammoIndex != -1 )
				{
					SetAmmoCount( GetLastPrimaryWeaponAmmo(), ammoIndex );
				}

				pWeapon->SetHasBeenReloaded( true );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CBaseEntity	*CTerrorPlayer::GiveNamedItem( const char *pszName, int iSubType, bool removeIfNotCarried, CBaseEntity *pSourceItem )
{
	EHANDLE pent;

	if ( !pszName || !pszName[0] )
		return  NULL;

	//if ( !IsAlive() )
	//	return NULL;

	if ( FStrEq( pszName, "health" ) )
	{
		// "health" is a fake for healing
		SetHealth( GetMaxHealth() );

		if ( !IsAlive() )
			return NULL;

		if ( IsIncapacitated() )
		{
			OnRevived();
		}

		TakeHealth( GetMaxHealth(), DMG_GENERIC );
		return NULL;
	}

	if ( FStrEq( pszName, "ammo" ) )
	{
		for ( int i=0; i<MAX_AMMO_TYPES; ++i )
		{
			Ammo_t *ammo = GetAmmoDef()->GetAmmoOfIndex( i );
			if ( ammo && (ammo->nDamageType & DMG_BULLET) != 0 )
			{
				int maxAmmo = ammo->pMaxCarry;
				const ConVar *maxAmmoVar = ammo->pMaxCarryCVar;
				if ( maxAmmoVar )
				{
					maxAmmo = maxAmmoVar->GetInt();
				}
				GiveAmmo( maxAmmo, i );
			}
		}
		return NULL;
	}


	char weaponName[ 256 ];

	MELEE_WEAPON_INFO_HANDLE hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInfoHandle( pszName );

	// Copy off the pointer to the original text that was provided
	// as a parameter to this function call, since code below
	// will eventually destroy that string. (sjb)
	const char *pszOriginalItemName = pszName;
	
	if ( hMeleeWeaponInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() ) 
	{
		Q_strncpy( weaponName, "weapon_melee", sizeof(weaponName) );
	}
	else if ( V_strncasecmp( pszName, "weapon_", 7 ) == 0 )
	{
		V_strncpy( weaponName, pszName, sizeof( weaponName ) );
	}
	else
	{
		V_snprintf( weaponName, sizeof( weaponName ), "weapon_%s", pszName );
	}
	V_strlower( weaponName );

	// Disallow 'give weapon_melee' or 'give melee'
	if ( FStrEq( weaponName, "weapon_melee" ) && hMeleeWeaponInfo == g_MeleeWeaponInfoStore.GetInvalidHandle() )
		return NULL;

	string_t iszItem = AllocPooledString( weaponName );	// Make a copy of the classname
	pszName = weaponName;

	pent = CreateEntityByName(pszName);
	if ( pent == NULL )
	{
		Msg( "NULL Ent '%s' in GiveNamedItem!\n", pszName );
		return NULL;
	}

	pent->SetLocalOrigin( EyePosition() );// Use eyes, not origin, or if touch fails the item risks falling through the ground
	pent->AddSpawnFlags( SF_NORESPAWN );

	if ( pSourceItem )
	{
		// copy over the glow type
		CGlowProperty *pSourceGlow = pSourceItem->GlowProp();
		CGlowProperty *pDestGlow = pent->GlowProp();
		if ( pSourceItem && pDestGlow )
		{
			pent->GlowProp()->SetGlowState( pSourceGlow->GetGlowState() );
			pent->GlowProp()->SetGlowRange( pSourceGlow->GetGlowRange() );
			pent->GlowProp()->SetGlowRangeMin( pSourceGlow->GetGlowRangeMin() );
			unsigned char r, g, b;
			pSourceGlow->GetGlowColorOverride( &r, &g, &b );
			pent->GlowProp()->SetGlowColorOverride( Color( r, g, b, 255 ) );
		}
	}

	// iSubType means "has been reloaded before" for L4D guns
	if ( iSubType )
	{
		CTerrorGun *pGun = dynamic_cast<CTerrorGun*>( (CBaseEntity*)pent );
		if ( pGun )
		{
			pGun->SetHasBeenReloaded( true );
		}
	}

	CTerrorWeapon *weapon = dynamic_cast<CTerrorWeapon*>( (CBaseEntity*)pent );
	Assert( weapon != NULL );
	if ( weapon )
	{
		if ( hMeleeWeaponInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() )
		{
			CTerrorMeleeWeapon *pMeleeWeapon = dynamic_cast< CTerrorMeleeWeapon * >( weapon );
			if ( pMeleeWeapon )
			{
				// Set the map script name so the spawn function treats this weapon like one
				// that was spawned by the map.
				pMeleeWeapon->SetMapScriptName( AllocPooledString(pszOriginalItemName) );
				pMeleeWeapon->SetMeleeWeaponInfoHandle( hMeleeWeaponInfo );
			}
		}

		DispatchSpawn( pent );

		// give us max ammo too...
		WEAPON_FILE_INFO_HANDLE	hWpnInfo = LookupWeaponInfoSlot( pszName );
		if ( hWpnInfo != GetInvalidWeaponInfoHandle() )
		{
			CCSWeaponInfo *pWeaponInfo = dynamic_cast< CCSWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );
			int nMaxCarry = GetAmmoDef()->MaxCarry( pWeaponInfo->iAmmoType, this );
			if ( pWeaponInfo && 
				nMaxCarry > 0 &&
				pWeaponInfo->iMaxClip1 > 0 )
			{
				weapon->SetExtraAmmoCount( nMaxCarry );
			}
		}

		weapon->AllowPlayerTouches( true );

		if ( m_isDoingRestoreNow )
		{
			weapon->SetPickedUpOnTransition();
		}		
	}

	m_bIsBeingGivenItem = true;
	if ( pent != NULL && !(pent->IsMarkedForDeletion()) ) 
	{
		CTerrorWeapon *weapon = ToTerrorWeapon(pent.Get());
		if ( weapon )
		{
			if ( BumpWeapon(weapon) )
			{
				weapon->OnPickedUp( this );
			}
		}
		else
		{
			pent->Touch( this );
		}
	}
	m_bIsBeingGivenItem = false;

	if ( weapon )
		weapon->AllowPlayerTouches( false );

	if ( removeIfNotCarried )
	{
		if ( weapon->GetOwner() != this )
		{
			UTIL_Remove( weapon );
			return NULL;
		}
	}

	return pent;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::DropWeapons( bool dropBasicPistol )
{
	return Named::CTerrorPlayer_DropWeapons.Invoke( [&]() -> void
	{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
		return;	// zombies don't drop weapons

	// Drop all weapons, except our pistol which we can destroy
	for ( int i=0; i < MAX_WEAPONS; i++ )
	{
		CBaseCombatWeapon *pWeapon = GetWeapon(i);
		if ( pWeapon != NULL )
		{
			switch( pWeapon->GetSlot() )
			{
			case WEAPON_SLOT_SECONDARY:
				pWeapon->DestroyItem();
				break;
			default:
				CSWeaponDrop( pWeapon );
				break;
			}
		}
	}
	}, this, dropBasicPistol );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::DropWeaponInSlot( int iSlot )
{
	bool bSuccess = false;

	CBaseCombatWeapon *pWeapon = Weapon_GetSlot( iSlot );
	if ( pWeapon )
	{
		bSuccess = CSWeaponDrop( pWeapon, false );
	}

	return bSuccess;
}

//--------------------------------------------------------------------------------------------------------
static void AddDamageTypeToString( char *damageTypeDetails, int len, int fullDamageType, int damageType, const char *name, bool *firstDamageType )
{
	if ( fullDamageType & damageType )
	{
		if ( !(*firstDamageType) )
		{
			V_strncat( damageTypeDetails, "|", len );
		}
		V_strncat( damageTypeDetails, name, len );

		*firstDamageType = false;
	}
}


//--------------------------------------------------------------------------------------------------------
static void AddDamageTypesToString( char *damageTypeDetails, int len, int damageType )
{
	bool firstDamageType = true;
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_CRUSH, "DMG_CRUSH", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BULLET, "DMG_BULLET", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_SLASH, "DMG_SLASH", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BURN, "DMG_BURN", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_VEHICLE, "DMG_VEHICLE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_FALL, "DMG_FALL", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BLAST, "DMG_BLAST", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_CLUB, "DMG_CLUB", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_SHOCK, "DMG_SHOCK", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_SONIC, "DMG_SONIC", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_ENERGYBEAM, "DMG_ENERGYBEAM", &firstDamageType );

	// DMG_BLAMELESS_FRIENDLY_FIRE is DMG_PREVENT_PHYSICS_FORCE
	//AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_PREVENT_PHYSICS_FORCE, "DMG_PREVENT_PHYSICS_FORCE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BLAMELESS_FRIENDLY_FIRE, "DMG_BLAMELESS_FRIENDLY_FIRE", &firstDamageType );

	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_NEVERGIB, "DMG_NEVERGIB", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_ALWAYSGIB, "DMG_ALWAYSGIB", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_DROWN, "DMG_DROWN", &firstDamageType );

	// DMG_FORCE_INCAPACITATE is DMG_PARALYZE
	// AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_PARALYZE, "DMG_PARALYZE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_FORCE_INCAPACITATE, "DMG_FORCE_INCAPACITATE", &firstDamageType );

	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_NERVEGAS, "DMG_NERVEGAS", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_POISON, "DMG_POISON", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_RADIATION, "DMG_RADIATION", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_DROWNRECOVER, "DMG_DROWNRECOVER", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_CHOKE, "DMG_CHOKE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_SLOWBURN, "DMG_SLOWBURN", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_REMOVENORAGDOLL, "DMG_REMOVENORAGDOLL", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_PHYSGUN, "DMG_PHYSGUN", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_PLASMA, "DMG_PLASMA", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_AIRBOAT, "DMG_AIRBOAT", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_DISSOLVE, "DMG_DISSOLVE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BLAST_SURFACE, "DMG_BLAST_SURFACE", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_DIRECT, "DMG_DIRECT", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_BUCKSHOT, "DMG_BUCKSHOT", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_HEADSHOT, "DMG_HEADSHOT", &firstDamageType );
	AddDamageTypeToString( damageTypeDetails, len, damageType, DMG_DISMEMBER, "DMG_DISMEMBER", &firstDamageType );
}


//--------------------------------------------------------------------------------------------------------
enum DamageResolutionType
{
	STILL_ALIVE,
	INCAPACITATED,
	KILLED,
};


//--------------------------------------------------------------------------------------------------------
void LogDamage( CTerrorPlayer *player, const CTakeDamageInfo &info, DamageResolutionType damageResolution )
{
	if ( mp_logdetail.GetInt() == 3 )
	{
		char attackerDetails[CEventLog::PLAYER_LOGINFO_SIZE];
		TheLog()->FormatPlayer( info.GetAttacker(), attackerDetails, sizeof( attackerDetails ) );

		char inflictorDetails[CEventLog::PLAYER_LOGINFO_SIZE];
		TheLog()->FormatPlayer( info.GetInflictor(), inflictorDetails, sizeof( inflictorDetails ) );

		char victimDetails[CEventLog::PLAYER_LOGINFO_SIZE];
		TheLog()->FormatPlayer( player, victimDetails, sizeof( victimDetails ) );

		int damageType = info.GetDamageType();
		char damageTypeDetails[256] = "";
		AddDamageTypesToString( damageTypeDetails, sizeof( damageTypeDetails ), damageType );

		switch ( damageResolution )
		{
		case STILL_ALIVE:
			UTIL_LogPrintf( "%s was hurt by %s, using %s to inflict %f damage of type %s\n",
				victimDetails, attackerDetails, inflictorDetails,
				info.GetDamage(), damageTypeDetails );
			break;

		case INCAPACITATED:
			UTIL_LogPrintf( "%s was incapacitated by %s, using %s to inflict %f damage of type %s\n",
				victimDetails, attackerDetails, inflictorDetails,
				info.GetDamage(), damageTypeDetails );
			break;

		case KILLED:
			UTIL_LogPrintf( "%s was killed by %s, using %s to inflict %f damage of type %s\n",
				victimDetails, attackerDetails, inflictorDetails,
				info.GetDamage(), damageTypeDetails );
			break;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::EmitSurvivorPainSound( const CTakeDamageInfo &info )
{
	CBaseEntity *attacker = info.GetAttacker();	
	Intensity::IntensityType stress = Intensity::NONE;

	// Build our criteria
	char modifiers[256] = "";
	bool dispatch = false;

	// Pain FX
	if ( attacker && attacker->MyCombatCharacterPointer() && ( !IsIncapacitated() || attacker != this ) )
	{
		if ( GetViewEntity() == this || GetViewEntity() == NULL )
		{
			color32_s color = { 255, 0, 0, ZombieDamageScreenFadeAlpha.GetFloat() };
			const float fadeTime = ZombieDamageScreenFadeDuration.GetFloat();
			UTIL_ScreenFade( this, color, fadeTime, 0.0f, FFADE_IN );
		}

		if ( (attacker->GetTeamNumber() == TEAM_ZOMBIE) && (info.GetDamageType() != DMG_POISON) && (info.GetDamageType() != DMG_CHOKE) )
		{
			if ( IsIncapacitated() )
			{
				if ( m_downAndBeatenTimer.IsElapsed() )
				{
					GetMusic()->OnDownAndBeaten();
				}
				m_downAndBeatenTimer.Start( 3.0f );
			}

			CTerrorPlayer *attackingPlayer = ToTerrorPlayer( attacker );
			if ( attackingPlayer )
			{
				if ( GetPounceAttacker() != attackingPlayer && !attackingPlayer->IsA( ZOMBIE_CHARGER )  )
				{
					EmitSound( "PlayerZombie.AttackHit" );
				}
			}
		}

		// Survivors scream for help when being Pounced on
		if ( ToTerrorPlayer( attacker ) && info.GetDamageType() == DMG_CLUB &&
			ToTerrorPlayer( attacker )->IsA( ZOMBIE_HUNTER ) &&
			GetPounceAttacker() == attacker )
		{
			// A Hunter is ripping me up from a Pounce
			if ( m_pounceScream || !IsIncapacitated() )
			{
				if ( m_vocalizeTimer.IsElapsed() || m_vocalizeTimer.GetRemainingTime() < 0.5f )
				{
					if ( developer.GetBool() )
					{
						Color clr = GetClientColor( this );
						ConColorMsg( clr, "%3.1f: %s Say( Player.ScreamWhilePounced )\n", gpGlobals->curtime, GetPlayerName() );
					}
					SpeakIfAllowed( "ScreamWhilePounced", SPEECH_PRIORITY_NORMAL );
					m_vocalizeTimer.Start( 2.0f );

					m_pounceScream = !m_pounceScream;
				}
			}
			else
			{
				if ( m_vocalizeTimer.IsElapsed() || m_vocalizeTimer.GetRemainingTime() < 0.5f )
				{
					V_strncat( modifiers, "PainLevel:Incapacitated", sizeof( modifiers ) );
					dispatch = true;
					m_pounceScream = !m_pounceScream;
				}
			}

			// not too much stress, because we're going to get a lot of these in rapid succession
			stress = Intensity::MODERATE;
		}
		else if ( IsIncapacitated() )
		{
			stress = Intensity::HIGH;
			V_strncat( modifiers, "PainLevel:Incapacitated", sizeof( modifiers ) );
			dispatch = true;
		}
		else
		{
			// emit pain sounds based on the amount of damage taken vs the amount of health we have left
			float painRatio = info.GetDamage()/GetHealth();

			if ( TheDirector->GetChallengeMode()->TempHealthOnly() )
			{
				painRatio = info.GetDamage()/GetHealthBuffer();
			}

			// normal damage
			if (painRatio < 0.2f)
			{
				V_strncat( modifiers, "PainLevel:Minor", sizeof( modifiers ) );
				stress = Intensity::MODERATE;
				dispatch = true;
			}
			else if (painRatio < 0.5f)
			{
				V_strncat( modifiers, "PainLevel:Major", sizeof( modifiers ) );
				stress = Intensity::HIGH;
				dispatch = true;
			}
			else
			{
				V_strncat( modifiers, "PainLevel:Critical", sizeof( modifiers ) );
				stress = Intensity::EXTREME;
				dispatch = true;
			}
		}
	}
	else if ( info.GetDamageType() == DMG_SHOCK || (info.GetDamageType() & DMG_BURN) )
	{
		// emit pain sounds based on the amount of damage taken vs the amount of health we have left
		float painRatio = info.GetDamage()/GetHealth();

		if ( TheDirector->GetChallengeMode()->TempHealthOnly() )
		{
			painRatio = info.GetDamage()/GetHealthBuffer();
		}

		// normal damage
		if (painRatio < 0.2f)
		{
			V_strncat( modifiers, "PainLevel:Minor", sizeof( modifiers ) );
			stress = Intensity::MODERATE;
			dispatch = true;
		}
		else if (painRatio < 0.5f)
		{
			V_strncat( modifiers, "PainLevel:Major", sizeof( modifiers ) );
			stress = Intensity::HIGH;
			dispatch = true;
		}
		else
		{
			V_strncat( modifiers, "PainLevel:Critical", sizeof( modifiers ) );
			stress = Intensity::EXTREME;
			dispatch = true;
		}
	}

	// non-FF damage increases our stress level
	if ( stress != Intensity::NONE )
	{
		if ( !attacker || !IsASurvivorTeam( attacker->GetTeamNumber() ) )
		{
			m_intensity.Increase( stress );
		}
	}

	// Dispatch our response
	if ( dispatch && m_painSurpressionTimer.IsElapsed() )
	{
		if ( attacker && attacker->IsPlayer() && attacker->GetTeamNumber() == TEAM_ZOMBIE )
		{
			CTerrorPlayer *terrorAttacker = ToTerrorPlayer(attacker);
			V_strncat( modifiers, ",SubjectIsA:", sizeof( modifiers ) );
			V_strncat( modifiers, ZombieClassName( terrorAttacker->GetClass() ), sizeof( modifiers ) );
		}

		// molotov's fire doesn't set people on fire.  it just burns them.
		// temporarily turn on the fire flag while we say our pain response.
		bool wasOnFire = IsOnFire();
		if ( info.GetDamageType() & DMG_BURN )
		{
			AddFlag( FL_ONFIRE );
			V_strncat( modifiers, ",DamageType:DMG_BURN", sizeof( modifiers ) );
		}
		if ( SpeakIfAllowed( "Pain", SPEECH_PRIORITY_NORMAL, modifiers ) )
		{
			m_painSurpressionTimer.Start( 1.5f );
		}
		if ( !wasOnFire )
		{
			RemoveFlag( FL_ONFIRE );
		}
	}
}


//--------------------------------------------------------------------------------------------------------


void CTerrorPlayer::EmitInfectedPainSound( const CTakeDamageInfo &info )
{
	const float MinPainDuration = 0.7f;

	if ( !m_vocalizePainTimer.IsElapsed() )
		return;

	m_vocalizePainTimer.Start(MinPainDuration);

	switch ( m_zombieClass )
	{
	case ZOMBIE_HUNTER:
		if ( info.GetDamageType() & DMG_CLUB  || info.GetDamageType() & DMG_BULLET)
		{
			Vocalize( "HunterZombie.PainShort" );

		}
		else
		{
			Vocalize( "HunterZombie.Pain" );
		}
		break;

	case ZOMBIE_SPITTER:
		if ( info.GetDamageType() & DMG_CLUB  || info.GetDamageType() & DMG_BULLET)
		{
			Vocalize( "SpitterZombie.PainShort" );
		}
		else
		{
			Vocalize( "SpitterZombie.Pain" );
		}

        break;
 
	case ZOMBIE_JOCKEY:
		if ( info.GetDamageType() & DMG_CLUB  || info.GetDamageType() & DMG_BULLET)
		{
			Vocalize( "JockeyZombie.PainShort" );

		}
		else
		{
			Vocalize( "JockeyZombie.Pain" );
		}
		break;

	case ZOMBIE_CHARGER:
		if ( info.GetDamageType() & DMG_CLUB  || info.GetDamageType() & DMG_BULLET)
		{
			Vocalize( "ChargerZombie.Pain" );
		}
		else
		{
			Vocalize( "ChargerZombie.Pain" );
		}
		break;

	case ZOMBIE_BOOMER:
		if ( info.GetDamageType() & DMG_CLUB  || info.GetDamageType() & DMG_BULLET )
		{
			Vocalize( "BoomerZombie.PainShort" );
		}
		else
		{
			Vocalize( "BoomerZombie.Pain" );
		}
		break;
	case ZOMBIE_SMOKER:
		if ( info.GetDamageType() & DMG_CLUB || info.GetDamageType() & DMG_BULLET)
		{
			Vocalize( "SmokerZombie.PainShort" );
			return;
		}
		else
		{
			Vocalize( "SmokerZombie.Pain" );
		}
		break;

	case ZOMBIE_TANK:
		if ( !IsIncapacitated() )
		{
			Vocalize( "HulkZombie.Pain", MinPainDuration );
		}
		break;
	}
}

ConVar common_dps_window( "common_dps_window", "2.0f", FCVAR_DEVELOPMENTONLY );
ConVar common_dps_spew( "common_dps_spew", "0", FCVAR_DEVELOPMENTONLY );

ConVar spit_scaling_min_common_dps( "spit_scaling_min_scale", "0.5", FCVAR_GAMEDLL | FCVAR_RELEASE, "minimum percent of maximum common dps required to start scaling down spit damage", true, 0.1, true, 1.0 );
ConVar spit_scaling_min_scale( "spit_scaling_min_scale", "0.35", FCVAR_GAMEDLL | FCVAR_RELEASE, "minimum scale to apply to spit damage when common dps is near max", true, 0.1, true, 1.0 );

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::CheckAttackFrequency( const CTakeDamageInfo &baseInfo, bool bSetTimer )
{
	Infected *infected = baseInfo.GetAttacker() ? baseInfo.GetAttacker()->MyInfectedPointer() : NULL;

	if ( infected )
	{
		float hitInterval = 1.0f;

		switch( GetDifficulty() )
		{
		case DIFFICULTY_EASY:		hitInterval = ZombieThrottleHitIntervalEasy.GetFloat();		break;
		case DIFFICULTY_NORMAL:		hitInterval = ZombieThrottleHitIntervalNormal.GetFloat();	break;
		case DIFFICULTY_HARD:		hitInterval = ZombieThrottleHitIntervalHard.GetFloat();		break;
		case DIFFICULTY_IMPOSSIBLE:	hitInterval = ZombieThrottleHitIntervalExpert.GetFloat();	break;
		}

		// throttle how often a Survivor can be slugged by an Infected
		// since Infected mobs can overlap and hit very quickly
		if ( m_punchedByInfectedTimer.HasStarted() && m_punchedByInfectedTimer.GetElapsedTime() < hitInterval )
		{
			// too frequent - ignore the hit 
			return 0;
		}
		else if ( bSetTimer )
		{
			// take the hit
			m_punchedByInfectedTimer.Start();

			// Track hits by commons into a sliding window so we can determine our recent dps from commons.
			// We'll use this to modify spit damage when mobbed

			float flWindowDuration = common_dps_window.GetFloat();

			// expire old events
			for ( int i = m_infectedDamageEvent.Count()-1; i >= 0 ; i-- )
			{
				if ( m_infectedDamageEvent.Element( i ).flTime < ( gpGlobals->curtime - flWindowDuration ) )
				{
					m_infectedDamageEvent.Remove( i );
				}
			}

			InfectedDamageEvent damageEvent;
			damageEvent.flDamage = baseInfo.GetDamage();
			damageEvent.flTime = gpGlobals->curtime;

			m_infectedDamageEvent.AddToTail( damageEvent );
		}
	}

	return 1;
}

float CTerrorPlayer::GetAutoAimRadius()
{
	if ( IsJockeyVictim() )
	{
		return 128.0f;
	}

	return BaseClass::GetAutoAimRadius();
}

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::OnTakeDamage_Alive( const CTakeDamageInfo &baseInfo )
{
	// track when we were last attacked by the enemy
	int attackerTeamNumber = baseInfo.GetAttacker() ? baseInfo.GetAttacker()->GetTeamNumber() : 0;
	if ( baseInfo.GetAttacker() && !baseInfo.GetAttacker()->IsWorld() )
	{
		if ( ( IsOnASurvivorTeam() && attackerTeamNumber == TEAM_ZOMBIE ) ||
			 ( GetTeamNumber() == TEAM_ZOMBIE && IsASurvivorTeam( attackerTeamNumber ) ) )
		{
			m_lastInjuredByEnemyTimer.Start();
		}
	}

	if ( IsOnASurvivorTeam() )
	{
		if ( baseInfo.GetAttacker() )
		{
			if ( CheckAttackFrequency( baseInfo, true ) == 0 )
				return 0;
		}
	}

	CTakeDamageInfo info = baseInfo;
	CBaseEntity *attacker = info.GetAttacker();	
	CBaseEntity *inflictor = info.GetInflictor();

	// modify damage by armor upgrades
	float initialDamage = info.GetDamage();
	if ( info.GetDamageType() & ( DMG_BULLET | DMG_SLASH | DMG_BLAST | DMG_CLUB | DMG_BUCKSHOT ) )
	{
		float damageRatio = 1.0f;

		// damage modifications for common infected hitting a Survivor 
		if ( attacker && 
			 attacker->MyCombatCharacterPointer() && 
			 attacker->MyCombatCharacterPointer()->IsA( ZOMBIE_NORMAL ) &&
			 IsOnASurvivorTeam() )
		{
			if ( IsIncapacitated() )
			{
				switch( GetDifficulty() )
				{
				case DIFFICULTY_EASY:		damageRatio = ZombieHitIncapFactorEasy.GetFloat();		break;
				case DIFFICULTY_NORMAL:		damageRatio = ZombieHitIncapFactorNormal.GetFloat();	break;
				case DIFFICULTY_HARD:		damageRatio = ZombieHitIncapFactorHard.GetFloat();		break;
				case DIFFICULTY_IMPOSSIBLE:	damageRatio = ZombieHitIncapFactorExpert.GetFloat();	break;
				}
			}
			else
			{
				// common infected deal half damage if they hit Survivors in the back
				Vector myForward;
				EyeVectors( &myForward );

				// we only care about 2D orientation, but we may want to adjust the angle cosine cvar, so renormalize
				myForward.z = 0.0f;
				myForward.NormalizeInPlace();

				Vector to = attacker->GetAbsOrigin() - GetAbsOrigin();
				to.z = 0.0f;
				to.NormalizeInPlace();

				if ( DotProduct( myForward, to ) < ZombieHitFromBehindCosine.GetFloat() )
				{
					damageRatio = ZombieHitFromBehindFactor.GetFloat();
				}

				// Lower the amount of damage from infected while chainsawing
				CTerrorWeapon * pWeapon = GetActiveTerrorWeapon();
				if ( pWeapon && pWeapon->GetWeaponID() == WEAPON_CHAINSAW )
				{
					CChainsaw *pChainsaw = dynamic_cast<CChainsaw *>(pWeapon);
					if ( pChainsaw->IsAttackActive() )
					{
						damageRatio *= ZombieHitChainsawerFactor.GetFloat();
					}
				}
			}
		}

		float adjustedDamage = damageRatio * initialDamage;

		info.SetDamage( adjustedDamage );
	}

	bool bZombieAttacker = ( attackerTeamNumber == TEAM_ZOMBIE );

	if ( !bZombieAttacker && IsA( ZOMBIE_JOCKEY ) && !IsJockeyAttacker() )
	{
		// If we're flying through the air as a jockey and take chanisaw or melee damage, we're dead.
		if ( ( GetGroundEntity() == NULL ) && ( info.GetDamageType() & ( DMG_CHAINSAW | DMG_SLASH | DMG_CLUB ) ) )
		{
			info.SetDamage( GetHealth() );
		}
	}

	if( !bZombieAttacker && IsA( ZOMBIE_HUNTER ) && IsAttemptingToPounce() )
	{
		// If we're flying through the air as a jockey and take chanisaw or melee damage, we're dead.
		if ( info.GetDamageType() & ( DMG_CHAINSAW | DMG_SLASH | DMG_CLUB ) )
		{
			info.SetDamage( GetHealth() );
		}
	}

	if ( info.GetDamageType() == DMG_CRUSH )
	{
		if ( inflictor && CanCausePlayerPhysicsDamage( inflictor ) )
		{
			// Throttle physics damage
			if ( m_physicsDamageSupressionTimer.HasStarted() && !m_physicsDamageSupressionTimer.IsElapsed() )
			{
				return 0.0f;
			}

			// Unless it's a huge object crushing us, don't take additional damage while incap
			if ( IsIncapacitated() && info.GetDamage() < 50.0f )
			{
				return 0.0f;
			}

			m_physicsDamageSupressionTimer.Start( 2.0f );
		}
	}

	if( info.GetDamageType() & DMG_SPITTER_ACID )
	{
		// Take far less damage if I am incapped or dominated
		if( IsIncapacitated() || IsDominatedBySpecialInfected() )
		{
			info.SetDamage( 1.0f );
		}
		else if( IsBot() )
		{
			// Go a little lighter on bot damage since they have a more 
			// difficult time reacting quickly and certainly to spit (sjb)
			info.ScaleDamage( 0.5f );
		}
		else
		{
			float flCommonDPSMax;

			switch( GetDifficulty() )
			{
			case DIFFICULTY_EASY:		flCommonDPSMax = MAX_COMMON_DAMAGE_EASY;	break;
			case DIFFICULTY_NORMAL:		flCommonDPSMax = MAX_COMMON_DAMAGE_NORMAL;	break;
			case DIFFICULTY_HARD:		flCommonDPSMax = MAX_COMMON_DAMAGE_HARD;	break;
			case DIFFICULTY_IMPOSSIBLE:	flCommonDPSMax = MAX_COMMON_DAMAGE_IMPOSSIBLE;	break;
			default:					flCommonDPSMax = -1;	Assert(0); break;
			}

			float flScaleSpitDmgThreshold = 0.5f;
			float flSpitDamageMinScale = 0.35f;

			if ( IsX360() || engine->IsDedicatedServerForXbox() )
			{
				flScaleSpitDmgThreshold = spit_scaling_min_common_dps.GetFloat();
				flSpitDamageMinScale = spit_scaling_min_scale.GetFloat();
			}

			if ( flCommonDPSMax > 0.0f && m_flPreviousFrameCommonDPS > ( flCommonDPSMax * flScaleSpitDmgThreshold ) )
			{
				// if common damage is in [0.5 1.0]
				// ramp down spit damage over [1.0 0.5]

				float flCommonDPSPercent = m_flPreviousFrameCommonDPS / flCommonDPSMax;

				float flSpitScale = RemapValClamped( flCommonDPSPercent, flScaleSpitDmgThreshold, 1.0, 1.0, flSpitDamageMinScale );

				// Scale the spit damage down, but not below 1 damage
				info.ScaleDamage( flSpitScale );

				if ( info.GetDamage() < 1.0f )
				{
					info.SetDamage( 1.0f );
				}
			}
		}		
	}

	// set damage type sustained
	m_bitsDamageType |= info.GetDamageType();

	// determine how much buffer health we'll lose if we don't have enough health to take the damage
	float bufferDamage = info.GetDamage() - GetHealth();
	bufferDamage = MAX( bufferDamage, 0 );
	float realDamage = MIN( info.GetDamage(), GetHealth() );
	if ( m_isGoingToDie && !IsIncapacitated() )
	{
		// If we are marked this way, then we have already been given a fake 1 hp (a few paragraphs down in a previous run of this func)
		// We don't want this fake hp to cut 1 from every future batch of damage we take, and we don't want the smoker to keep re-adding it
		// as blue health.
		bufferDamage++;
		realDamage--;
	}

	if( IsSpecialType( GetClass() ) )
	{
		if( (info.GetDamageType() & DMG_BURN) && (info.GetDamageType() & DMG_DIRECT) && !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			// A burning special is taking damage from its flame.
			info.ScaleDamage( z_special_burn_dmg_scale.GetFloat() );
		}
	}

	// Allow 0 damage FF to fall through to pain sounds...
	if ( !CBaseCombatCharacter::OnTakeDamage_Alive( info ) && initialDamage > 0.0f )
		return 0;

	LogDamage( this, info, STILL_ALIVE );

	// TERROR: Pain buffer prevents death for a time
	float bufferLeft = GetHealthBuffer() - bufferDamage;
	if ( GetHealth() < 1 && bufferLeft > 0.0f )
	{
		m_isGoingToDie = true;
		SetHealth( 1 );

		SetHealthBuffer( bufferLeft );		
	}

	InhibitCalm( SurvivorCalmDamageDelay.GetFloat() );

	CTerrorGun *gun = ToTerrorGun(GetActiveWeapon());
	if ( gun )
	{
		gun->UnZoom();
	}

	CBaseAbility *ability = GetCustomAbility();
	if ( ability )
	{
		ability->OnOwnerTakeDamage( info );
	}

	if ( IsOnASurvivorTeam() && attacker && (attacker->GetTeamNumber() == TEAM_ZOMBIE) )
	{
		if( info.GetDamageType() & DMG_CLUB )
		{
			const float JUMP_SUPRESS_TIME = 1.0f;
			// If we are hit with a normal attack from a zombie, then we lose the ability to jump for a second
			m_jumpSupressedUntil = gpGlobals->curtime + JUMP_SUPRESS_TIME;
		}
		else if( info.GetDamageType() & (DMG_SPITTER_ACID) )
		{
			// Notify this player they were hurt by spit so they can move.
			OnHurtBySpit();
		}
	}

	// being hit while revived cancels the revive - not for ledge hangers (Unless a BOT is reviving me (sjb:bots))
	if ( IsIncapacitated() && IsOnASurvivorTeam() && IsBeingRevived() && !IsHangingFromLedge() && !GetRevivingPlayer()->IsBot() ) 
	{
		if ( (info.GetDamageType() & DMG_DO_NOT_INTERRUPT) == 0 && info.GetDamageType() != DMG_POISON && (info.GetDamageType() & DMG_BURN) == 0 && (info.GetDamageType() & DMG_DROWN) == 0 && attacker && !IsASurvivorTeam( attacker->GetTeamNumber() ) )
		{
			StopBeingRevived( true );
		}
	}

	// being hit while pouring gas in scavenge mode ( or versus mode! ) will reset the pour
	if ( ( CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsVersusMode() ) && IsPerformingAction() && GetCurrentUseAction() == USE_ACTION_GAS_CAN )
	{
		if ( ( attacker && !IsASurvivorTeam( attacker->GetTeamNumber() ) ) || info.GetDamageType() & ( DMG_SPITTER_ACID | DMG_BURN ) )
		{
			ResetActionProgress();

			// If we just got hit by a special who is a human, we want to send an event
			CTerrorPlayer *special = ToTerrorPlayer( attacker );
			if ( special )
			{
				if ( IGameEvent * event = gameeventmanager->CreateEvent( "gascan_pour_interrupted" ) )
				{
					event->SetInt( "userid", special->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}
		}
	}

	if ( IsOnASurvivorTeam() )
	{
		EmitSurvivorPainSound( info );
	}
	else
	{
		EmitInfectedPainSound( info );
	}

	// fire global game event if the damage is non-zero
	if ( info.GetDamage() > 0 || !IsDominatedBySpecialInfected() )
	{
		FirePlayerHurtEvent( info );
	}

	if ( IsOnASurvivorTeam() && !IsIncapacitated() && attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE && baseInfo.GetDamageType() == DMG_CLUB  )
	{
		// Being hit by a zombie punches our view a little.
		float punchPitch = RandomFloat( ZombieClawHitPitchMin.GetFloat(), ZombieClawHitPitchMax.GetFloat() );
		float punchYaw = RandomFloat( ZombieClawHitYawMin.GetFloat(), ZombieClawHitYawMax.GetFloat() );
		QAngle punchQangle(punchPitch,punchYaw,0);
		SetPunchAngle(punchQangle);
	}

	if ( IsOnASurvivorTeam() && attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE )
	{
		DoAnimationEvent( GetFlinchEvent( info ) );
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE && attacker && IsASurvivorTeam( attacker->GetTeamNumber() ) && !IsA( ZOMBIE_TANK ) )
	{
		DoAnimationEvent( GetFlinchEvent( info ) );
	}
	
	// track when we were hurt last
	m_previousInjuredTime = m_lastInjuredTimer.GetStartTime();
	m_lastInjuredTimer.Start();

	if ( info.GetDamageType() & DMG_BURN )
	{
		m_lastBurnTimer.Start();
	}

	// Handle rumbles from damage
	if ( ( info.GetDamageType() & DMG_CLUB ) || 
		 ( info.GetDamageType() & DMG_SLASH ) ||
		 ( info.GetDamageType() & DMG_MELEE ) || 
		 ( info.GetDamageType() & DMG_BURN ) ||
		 ( info.GetDamageType() & DMG_BULLET ) ||
		 ( info.GetDamageType() & DMG_SPITTER_ACID ) )
	{
		float flDamage = info.GetDamage();
		if ( flDamage > 25.0f )
		{
			RumbleEffect( RUMBLE_DMG_HIGH, 0, RUMBLE_FLAG_RESTART );
		}
		else if ( flDamage > 5.0f )
		{
			RumbleEffect( RUMBLE_DMG_MED, 0, RUMBLE_FLAG_RESTART );
		}
		else
		{
			RumbleEffect( RUMBLE_DMG_LOW, 0, RUMBLE_FLAG_RESTART );
		}
	}

	return 1;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::RecordDamageTaken( const char *szDamageDealer, int iDamageTaken )
{
	// Only want to track damage that occurs when the player is not incapped.
	// CCSPlayer will call into this function, so the incap check is needed here too.
	if ( !IsIncapacitated() )
	{
		m_checkpointDamageTaken += iDamageTaken;
	}

	BaseClass::RecordDamageTaken( szDamageDealer, iDamageTaken );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanBeShoved( CBaseEntity *pAttacker ) const
{
	if( IsA( ZOMBIE_CHARGER ) )
		return false;

	// This is the old default for everyone.
	return true;
}

//--------------------------------------------------------------------------------------------------------
PlayerAnimEvent_t CTerrorPlayer::GetFlinchEvent( const CTakeDamageInfo &info )
{
	PlayerAnimEvent_t eventType = PLAYERANIMEVENT_FLINCH_FRONT;
	Vector dir = info.GetDamageForce();
	if ( !dir.IsZero() )
	{
		dir.NormalizeInPlace();
		QAngle flinchAngles;
		VectorAngles( dir, flinchAngles );

		float yawDelta = AngleNormalize( EyeAngles()[YAW] - flinchAngles[YAW] + 180 );
		float absYawDelta = fabs( yawDelta );

		if ( absYawDelta < 90.0f )
		{
			return PLAYERANIMEVENT_FLINCH_FRONT;
		}
		else
		{
			return PLAYERANIMEVENT_FLINCH_BACK;
		}
	}

	return eventType;
}




//--------------------------------------------------------------------------------------------------------
/**
 * Called when our latest attack succeeds, didIncapacitate is true if THIS attack incapacitated the victim
 */
void CTerrorPlayer::OnAttackSuccess( CBaseCombatCharacter *victim, bool didIncapacitate )
{
	if ( IsA( ZOMBIE_TANK ) && IsAlive() && !IsIncapacitated() && !IsStaggering() && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// celebrate the hit with a rage display if we're on EASY, or if we incapped someone
		if ( (didIncapacitate || GetDifficulty() == DIFFICULTY_EASY) && victim && victim->IsPlayer() )
		{
			CTerrorPlayer *playerVictim = ToTerrorPlayer( victim );
			if ( playerVictim->IsIncapacitated() || GetDifficulty() == DIFFICULTY_EASY )
			{
				DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 0 );
				return;
			}
		}

		DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 1 );
		return;
	}
}


//--------------------------------------------------------------------------------------------------------
RagdollType CTerrorPlayer::GetRagdollType( void ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( IsA( ZOMBIE_TANK ) )
		{
			return RAGDOLL_BOSS;
		}

		return RAGDOLL_SPECIAL;
	}

	return RAGDOLL_SURVIVOR;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CreateRagdollEntity( const CTakeDamageInfo &info )
{
	if ( IsOnASurvivorTeam() )
	{
		if ( !IsFallingFromLedge())
		{
#ifdef DBGFLAG_ASSERT
			// Create and animate a survivor dying
			CSurvivorDeathModel *pDeadSurvivor = 
#endif
				CSurvivorDeathModel::Create( this );

			Assert( pDeadSurvivor );
			return;
		}
	}

	if ( !DidAbort() )
	{
		if ( IsA( ZOMBIE_BOOMER ) )
		{
			if ( GetGender() == GENDER_FEMALE )
			{
				SetModel( "models/infected/limbs/exploded_boomette.mdl" );
			}
			else
			{
				SetModel( "models/infected/limbs/exploded_boomer.mdl" );
			}

			m_nForceBone = 0;
			m_vecTotalBulletForce.Init();
		}
		BaseClass::CreateRagdollEntity( info );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SelectDeathPose( const CTakeDamageInfo &info )
{
	if ( IsA( ZOMBIE_BOOMER ) )
	{
		SetDeathPose( ACT_INVALID );
		SetDeathPoseFrame( 0 );
		return;
	}

	if ( IsPlayingDeathAnim() )
	{
		SetDeathPose( ACT_INVALID );
		SetDeathPoseFrame( 0 );
		return;
	}

	if ( IsOnASurvivorTeam() )
	{
		CTerrorPlayer *pTerrorAttacker = ToTerrorPlayer( info.GetAttacker() );

		if( pTerrorAttacker != NULL && pTerrorAttacker->IsA( ZOMBIE_CHARGER ) )
		{
			// Let the charger impact fling our ragdoll instead of playing a death anim.
			// Boost force.
			m_vecTotalBulletForce *= 100.0f;
			SetDeathPose( ACT_INVALID );
			SetDeathPoseFrame( 0 );
			return;
		}
	}

	if ( IsIncapacitated() )
	{
		MDLCACHE_CRITICAL_SECTION();
		SetDeathPose( SelectWeightedSequence( ACT_DIE_INCAP ) );
		SetDeathPoseFrame( 1 );
	}
	else 
	{
		BaseClass::SelectDeathPose( info );
	}
}

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::SelectWeightedSequence( Activity activity )
{
	if ( activity == ACT_TERROR_ATTACK_MOVING && IsA( ZOMBIE_TANK ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			// In versus, force the tank to always do a right-armed horizontal swipe
			int attackSequence = LookupSequence( "Hulk_RunAttack1_Gesture" );
			if ( attackSequence != ACT_INVALID )
				return attackSequence;
		}
	}
	return BaseClass::SelectWeightedSequence( activity );
}

//--------------------------------------------------------------------------------------------------------
class NearestPlayer
{
	Vector m_vecSrc;
	float m_flNearestDistance;
	CTerrorPlayer *m_pNearestPlayer;
	CTerrorPlayer *m_pException;
public:
	NearestPlayer( const Vector &vecSrc, CTerrorPlayer *exception )
	{
		m_vecSrc = vecSrc;
		m_pNearestPlayer = NULL;
		m_pException = exception;
		m_flNearestDistance = 60000.0f;
	}

	bool operator()( CTerrorPlayer *player )
	{
		float distance = player->WorldSpaceCenter().DistTo( m_vecSrc  );
		if ( distance < m_flNearestDistance && player != m_pException )
		{
			m_flNearestDistance = distance;
			m_pNearestPlayer = player;
		}

		return true;
	}

	CTerrorPlayer *GetNearestPlayer() { return m_pNearestPlayer; }
};

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Event_Killed( const CTakeDamageInfo &info )
{
	bool wasGhost = IsGhost();

	Vector eyePos = EyePosition();

	m_timeOfDeath = gpGlobals->curtime;
	m_deathPos = GetAbsOrigin();

	if( CTerrorGameRules::HasPlayerControlledZombies() && info.GetAttacker() != NULL && (FClassnameIs( info.GetAttacker(), "trigger_hurt" ) || FClassnameIs( info.GetAttacker(), "trigger_hurt_ghost" ) ) )
	{
		// I was killed by a kill trigger, so I have fallen/been carried out of the world.
		if( IsCarryVictim() )
		{
			// I am a carry victim and I hit the trigger before the charger carrying me (otherwise I would no longer be a victim)
			// Award the charger points for killing me.
			GetCarryAttacker()->AddSurvivorDamage( 300, false, GetCharacter() );
		}
		else if( GetPlayerAnimState()->IsHitByCharger() )
		{
			CTerrorPlayer *pThrower = ToTerrorPlayer( GetOtherResponsibleForMovement() );

			if( pThrower != NULL )
			{
				// I was thrown through the air by a charger who impacted me while already carrying a survivor.
				// Give that charger credit for my death.
				pThrower->AddSurvivorDamage( 300, false, GetCharacter() );
			}
		}
		else if( IsCarryAttacker() )
		{
			// I am a carry attacker and I hit the trigger before my victim (otherwise they would already be dead and I would no longer be a carrier)
			// Award myself points for killing the victim
			AddSurvivorDamage( 300, false, GetCarryVictim()->GetCharacter() );
		}
	}

	if ( IsOnASurvivorTeam() )
	{
		m_checkpointDeaths++;

		CTerrorPlayer *attacker = ToTerrorPlayer( info.GetAttacker() );
		if ( attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE )
		{
			attacker->OnKilledSurvivor( GetCharacter() );
		}

		if ( info.GetDamageType() & DMG_CHOKE || IsHangingFromTongue() )
		{
			EmitSound( "Player.NeckSnap" );
		}

		HighestFlowDistance maxFlow;
		ForEachTerrorPlayer( maxFlow );
		m_farthestSurvivorFlowAtDeath = maxFlow.m_flow;

		TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
		if ( area && area->GetFlowDistance() >= 0.0f )
		{
			m_farthestSurvivorFlowAtDeath = MAX( m_farthestSurvivorFlowAtDeath, area->GetFlowDistance() );
		}

		GetMusic()->OnKilled(m_bleedingOutActive);

		// We have a spoogy bleed-out blood system to put on the ground below us.  Neck happens to be better than Origin (it's below our butt).
		if ( GetAbsVelocity().AsVector2D().IsLengthLessThan( 10.0f ) && GetAbsVelocity().z < 10.0f )
		{
			// A straight death is possibly going to wing our ragdoll away.  We'll need a separate effect for that.
			Vector bleedSpot = GetAbsOrigin();
			QAngle bleedAngles;

			const float flatGroundRadius = 48.0f;
			if ( UTIL_IsGroundLevel( flatGroundRadius, bleedSpot, VEC_DUCK_HULL_MAX.z, MASK_SOLID_BRUSHONLY, this ) )
			{
				trace_t trace;
				UTIL_TraceLine( bleedSpot, bleedSpot + Vector(0,0,-75), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_DEBRIS, &trace );
				if ( trace.fraction < 1.0f && !trace.startsolid )
				{
					if ( trace.m_pEnt && !trace.m_pEnt->ClassMatches( "prop_*" ) )
					{
						Vector groundBelowUs = trace.endpos;
						VectorAngles( Vector (trace.plane.normal.x, trace.plane.normal.z, -trace.plane.normal.y), bleedAngles );
						CDisablePredictionFiltering sendToSurvivor;
						DispatchParticleEffect( "blood_bleedout", groundBelowUs, bleedAngles, this );
					}
				}
			}
		}
	}
	else
	{
		m_farthestSurvivorFlowAtDeath = 0.0f;
	}

	if ( IsA( ZOMBIE_TANK ) )
	{
		// if we were playing the tank and were just killed then we have consumed all of our tickets
		m_tankTickets = 0;
	}
	else if ( IsA( ZOMBIE_SPITTER ) )
	{
		// Killed event. Again, this can't be in the spitter class since we need it in all game types.
		IGameEvent* event = gameeventmanager->CreateEvent( "spitter_killed" );
		if ( event )
		{
			CTerrorPlayer* pAttacker = ToTerrorPlayer( info.GetAttacker() );
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "attacker", pAttacker ? pAttacker->GetUserID() : 0 );
			gameeventmanager->FireEvent( event );
		}			
	}
	else if ( IsA( ZOMBIE_BOOMER ) )
	{
		CVomit *vomit = dynamic_cast< CVomit * >(GetCustomAbility());
		if ( vomit && vomit->IsActive() )
		{
			vomit->StopVomitEffect();
		}

		VisibilityMonitor_RemoveEntity( this );
	}
	else if ( IsA( ZOMBIE_CHARGER ) )
	{
		if( GetQueuedPummelVictim() != NULL )
		{
			// Just in case we deposited our victim in a solid. It's rare, but super annoying.
			GetQueuedPummelVictim()->WarpToValidPositionIfStuck();

			// We're dying, so clear out our queued state
			GetQueuedPummelVictim()->SetMoveType( MOVETYPE_WALK );
			GetQueuedPummelVictim()->SetParent( NULL );

			GetQueuedPummelVictim()->m_queuedPummelAttacker = NULL;
			m_queuedPummelVictim.Set( NULL );
		}
	}

	CTakeDamageInfo subinfo = info;
	if ( (info.GetDamageType() & DMG_FALL) && !info.GetAttacker()->IsPlayer() && m_pusher.Get() != NULL )
	{
		subinfo.SetAttacker( m_pusher.Get() );
	}

	if ( (info.GetDamageType() & DMG_FALL) && !info.GetAttacker()->IsPlayer() && m_vomitingPlayer.Get() != NULL )
	{
		subinfo.SetAttacker( m_vomitingPlayer.Get() );
	}

	CL4D_GameStats.Event_ActorKilled( this, subinfo );

	// Log the full info for debugging
	LogDamage( this, subinfo, KILLED );

	// Release anyone I'm holding, or who is holding me.
	if ( GetTongueVictim() )
		AbilityDebug( GetTongueVictim(), "Tongue letting go on death." );
	ReleaseTongueVictim();
	if ( m_tongueOwner.Get() )
	{
		m_tongueOwner.Get()->ReleaseTongueVictim();
	}

	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	if ( IsJockeyAttacker() )
	{
		OnRideEnded( ToTerrorPlayer( info.GetAttacker() ) );
	}

	if( IsCarryVictim() )
	{
		GetCarryAttacker()->OnCarryEnded( true, false );
	}

	if( IsCarryAttacker() )
	{
		OnCarryEnded( true, false );
	}
		
	// Create a Response signal for the killer.  (There is no EventKilledSomebody, I think to prevent duplication of stuff.)
	if ( info.GetAttacker() && GetTeamNumber() == TEAM_ZOMBIE && ToTerrorPlayer(info.GetAttacker()) )
	{
		//I'm a zombie, and you killed me so react
		CTerrorPlayer *killer = ToTerrorPlayer(info.GetAttacker());
		char modifiers[256] = "";
		float dist = killer->GetAbsOrigin().DistTo( GetAbsOrigin() );
		Q_snprintf( modifiers, sizeof( modifiers ), "SubjectIsA:%s,Distance:%f", ZombieClassName( GetClass() ), dist );
		killer->SpeakIfAllowed( "KilledZombie", SPEECH_PRIORITY_NORMAL, modifiers );
	}
	else if ( IsOnASurvivorTeam() )
	{
		// Suicide/team change is DMG_NEVERGIB with 0 damage...
		if ( info.GetDamageType() != DMG_NEVERGIB || info.GetDamage() != 0 )
		{
			char modifiers[256] = "";

			// The Who that comes through in the rules will be the person speaking, so this is needed to decide who is being talked about.
			V_strncat( modifiers, "DeadCharacter:", sizeof( modifiers ) );
			V_strncat( modifiers, SurvivorCharacterName( GetCharacter() ), sizeof( modifiers ) );

			// I'm a survivor, so all (other) survivors get to react
			CTerrorPlayer *killer = ToTerrorPlayer( info.GetAttacker() );
			if ( killer != NULL )
			{
				if ( killer->GetTeamNumber() == TEAM_ZOMBIE )
				{
					V_strncat( modifiers, ",SubjectIsA:", sizeof( modifiers ) );
					V_strncat( modifiers, ZombieClassName( killer->GetClass() ), sizeof( modifiers ) );
				}
				else
				{
					V_strncat( modifiers, ",SubjectTeam:Survivor", sizeof( modifiers ) );
				}
			}

			DispatchResponseToSurvivorsWithVisibility dispatcher( "SurvivorDied", modifiers, this );
			ForEachTerrorPlayer(dispatcher);
		}

		// Store our current primary weapon info
		m_iLastPrimaryWeaponID = WEAPON_NONE;
		CTerrorWeapon *pPrimaryWeapon = assert_cast< CTerrorWeapon * >( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
		if ( pPrimaryWeapon ) 
		{
			m_iLastPrimaryWeaponID = pPrimaryWeapon->GetWeaponID();

			// Don't restore more than max carry ammo
			int iPrimaryAmmoType = pPrimaryWeapon->GetPrimaryAmmoType();
			int iMaxCarry = GetAmmoDef()->MaxCarry( iPrimaryAmmoType, this );

			if ( pPrimaryWeapon->UsesPrimaryAmmo() )
			{
				SetLastPrimaryWeaponAmmo( MIN( GetAmmoCount( iPrimaryAmmoType ) + pPrimaryWeapon->m_iClip1, iMaxCarry ) );
			}
			else
			{
				SetLastPrimaryWeaponAmmo( 0 );
			}			
		}

		// Store our current secondary weapon info - don't worry about ammo since it should be infinite
		m_iLastSecondaryWeaponID = WEAPON_NONE;
		CTerrorWeapon *pSecondaryWeapon = assert_cast< CTerrorWeapon * >( Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
		if ( pSecondaryWeapon ) 
		{
			m_iLastSecondaryWeaponID = pSecondaryWeapon->GetWeaponID();	

			if ( pSecondaryWeapon->IsDualWielding() )
			{
				m_bLastHadElites = true;
			}

			// Handle non-WEAPON_PISTOL weapons that are valid to have while incapped
			// Detach and make it invisible
			if ( m_iLastSecondaryWeaponID != WEAPON_PISTOL )
			{
				// Put the weapon away to stop effects (chainsaw) before detaching it.
				pSecondaryWeapon->Holster( NULL );

				Weapon_Detach( pSecondaryWeapon );

				pSecondaryWeapon->AddEffects( EF_NODRAW );
				m_hRestoreSecondaryWeapon = pSecondaryWeapon;

				// don't give them another weapon, they're dead
			}
		}
	}

	// We have to catch this case here, before we call BaseClass::EventKilled()
	if( IsA( ZOMBIE_HUNTER ) && IsPouncing() )
	{
		CTerrorPlayer *killer = ToTerrorPlayer( info.GetAttacker() );

		if( killer != NULL )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "pounce_stopped" );
			if( event )
			{
				event->SetInt("userid", killer->GetUserID() );
				event->SetInt("victim", GetPounceVictim()->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	// TERROR
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		// a zombie dying adds intensity proportional to distance
		ZombieDeath death( this, GetClass() );
		ForEachPlayer( death );

		TheDirector->OnZombieRemoved( this );

		SetClassState(ZOMBIE_STATE_NORMAL);

		// after dying in versus mode, zombies default to spectating the nearest teammate
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			NearestPlayer nearest( info.GetAttacker() ? info.GetAttacker()->WorldSpaceCenter() : WorldSpaceCenter(), this );
			ForEachPlayerZombie( nearest );

			if ( nearest.GetNearestPlayer() )
			{
				SetObserverTarget( nearest.GetNearestPlayer() );
			}
		}

		if ( info.GetDamageCustom() == TERROR_DMG_CUSTOM_EXPLOSIVE_BARREL && info.GetAttacker() )
		{
			CBasePlayer *pPlayer = ToBasePlayer( info.GetAttacker() );
			if ( pPlayer )
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "infected_explosive_barrel_kill" );
				if ( event )
				{
					event->SetInt( "userid", pPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}		
		}
	}
	else if ( IsOnASurvivorTeam() )
	{
		// award survivor kills to the zombie that killed us
		if (info.GetAttacker() && info.GetAttacker()->IsPlayer())
		{
			CTerrorPlayer *attacker = (CTerrorPlayer *)info.GetAttacker();
			if (attacker->GetTeamNumber() == TEAM_ZOMBIE)
			{
				++attacker->m_survivorKills;
			}
		}
	}

	// cache this off before it gets cleared in the base class
	bool bCustomAbilityActive = IsCustomAbilityActive();

	BaseClass::Event_Killed( subinfo );

	if ( GetTeamNumber() == TEAM_ZOMBIE && !DidAbort() && !wasGhost )
	{
		bool bSpecial = true;

		if (IsA( ZOMBIE_BOOMER ))
		{
			BossKilledMusic music(ZOMBIE_BOOMER);
			ForEachSurvivor( music );

			if( GetVariantType() == VARIANT_BOOMER_LEAKER )
			{
				Vector forward;
				GetVectors( &forward, NULL, NULL );
				CInferno *inferno = (CInferno *)CBaseEntity::Create( "inferno", GetAbsOrigin(), QAngle( 0, 0, 0 ), this );
				inferno->StartBurning( GetAbsOrigin(), Vector( 0,0,1), forward * 128.0f );
				inferno->SetMaxFlames( 2 );
			}

			CBasePlayer *attacker = ToBasePlayer( info.GetAttacker() );

			float maxDamage = 100.0f;
			float innerRadius = ZombieExplodingInnerRadius.GetFloat();
			float outerRadius = ZombieExplodingOuterRadius.GetFloat();
			switch ( GetDifficulty() )
			{
			case DIFFICULTY_EASY:
			case DIFFICULTY_NORMAL:
				maxDamage = 30.0f;
				innerRadius = ZombieExplodingOuterRadius.GetFloat() * 0.9f;	// 180 for a 200 outer radius
				break;
			case DIFFICULTY_HARD:
				maxDamage = 49.0f;
				innerRadius = ZombieExplodingOuterRadius.GetFloat() * 0.9f;	// 180 for a 200 outer radius
				break;
			}

			if ( info.GetDamageType() == DMG_FALL )
			{
				innerRadius = ZombieExplodingSplatRadius.GetFloat();
				outerRadius = ZombieExplodingSplatRadius.GetFloat();
			}

			if ( CTerrorGameRules::HasPlayerControlledZombies() && info.GetAttacker() == this )
			{
				// A boomer explosion is a particle party
				CDisablePredictionFiltering sendToExplodingPlayer;
				DispatchParticleEffect( "boomer_explode", GetAbsOrigin(), QAngle(0,0,1) );
				EmitSound( "BoomerZombie.Detonate" );
			}
			else
			{
				if( GetVariantType() == VARIANT_BOOMER_LEAKER )
				{
					// Do the normal exploding boomer effect, but do damange instead of making anyone 'it'
					CDisablePredictionFiltering sendToExplodingPlayer;
					DispatchParticleEffect( "boomer_explode", GetAbsOrigin(), QAngle(0,0,1) );
					EmitSound( "BoomerZombie.Detonate" );

					CTakeDamageInfo info(
						this,						
						this,						
						Vector( 0,0,ZombieExplodingForce.GetFloat() ),	// damage force (only magnitude is used)
						WorldSpaceCenter(),						// damage position,
						maxDamage,							// damage inside the inner radius
						DMG_BLAST );
					CreateExplosion( info, innerRadius, outerRadius, EXPLOSION_FX_GRENADE );
				}
				else
				{
					// "credit" the boomer's killer with the explosion's kills
					CTakeDamageInfo info(
						this,						// inflictor
						(attacker)?attacker:this,	// attacker
						Vector( 0,0,ZombieExplodingForce.GetFloat() ),	// damage force (only magnitude is used)
						WorldSpaceCenter(),						// damage position,
						maxDamage,					// damage inside the inner radius
						DMG_BOOMER_BLAST );  
					CreateExplosion( info, innerRadius, outerRadius, EXPLOSION_FX_BOOMER );
				}
			}

			// 
			// Test whether the explosion caused bile to get on the survivors
			//
			ITCounter numIT;
			ForEachSurvivor( numIT );

			IGameEvent * event = gameeventmanager->CreateEvent( "boomer_exploded" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				event->SetInt( "attacker", attacker ? attacker->GetUserID() : 0 );
				event->SetBool( "splashedbile", numIT.GetCount() > 0 );
				gameeventmanager->FireEvent( event );
			}
		}
		else if (IsA( ZOMBIE_TANK ))
		{
			// Moved to start of death.  Vocalize( "HulkZombie.Die" );
			BossKilledMusic music(ZOMBIE_TANK);
			ForEachTerrorPlayer( music );
		}
		else if (IsA( ZOMBIE_SMOKER ))
		{
			EmitSound( "SmokerZombie.Death" );
			EmitSound( "SmokerZombie.Explode" );

			BossKilledMusic music(ZOMBIE_SMOKER);
			ForEachSurvivor( music );

			// emit toxic gas cloud
			CDisablePredictionFiltering sendToAll;
			DispatchParticleEffect( "smoker_smokecloud", GetAbsOrigin(), GetAbsAngles(), this );
			DispatchParticleEffect( "smoker_smokecloud_camera", GetAbsOrigin(), GetAbsOrigin() + Vector (0, 0, 24 ), vec3_angle, NULL );

			// Hide the waggly tongues (in mouth and on the head).
			int tongueGroup = FindBodygroupByName( "tongue" );
			SetBodygroup( tongueGroup, 1 );
			int mulletTongueGroup = FindBodygroupByName( "mulletTongue" );
			SetBodygroup( mulletTongueGroup , 1 );
		}
		else if (IsA( ZOMBIE_HUNTER ))
		{
			BossKilledMusic music(ZOMBIE_HUNTER);
			ForEachSurvivor( music );
	
			EmitSound( "HunterZombie.Death" );
		}
		else if (IsA( ZOMBIE_CHARGER ))
		{
			OnPummelEnded( true, ToTerrorPlayer( info.GetAttacker() ) );

			BossKilledMusic music(ZOMBIE_CHARGER);
			ForEachSurvivor( music );

			IGameEvent* event = gameeventmanager->CreateEvent( "charger_killed" );
			if ( event )
			{
				CTerrorPlayer* pAttacker = ToTerrorPlayer( info.GetAttacker() );
				event->SetInt( "userid", GetUserID() );
				event->SetInt( "attacker", pAttacker ? pAttacker->GetUserID() : 0 );
				CTerrorWeapon* pWeapon = ToTerrorWeapon( info.GetWeapon() );
				if ( pWeapon && pWeapon->GetWeaponID() == WEAPON_MELEE )
				{
					event->SetBool( "melee", true );
				}
				else
				{
					event->SetBool( "melee", false );
				}
				event->SetBool( "charging", bCustomAbilityActive );
				gameeventmanager->FireEvent( event );
			}			

			EmitSound( "ChargerZombie.Death" );

			// Stop playing any animations, because they'll continue to generate animevents, and I'm supposed to be dead.
			SetPlaybackRate( 0.0f );
		}
		else if (IsA( ZOMBIE_SPITTER ))
		{
			// Drop a small puddle of acid.
			trace_t trace;
			const float depth = g_Zone.DeathSpitDepth ? g_Zone.ReadDeathSpitDepth() : 240.0f;
			UTIL_TraceLine( WorldSpaceCenter(), WorldSpaceCenter() - Vector( 0, 0, depth ), MASK_SHOT, this,
							COLLISION_GROUP_NONE, &trace );
			CInsectSwarm *inferno = (CInsectSwarm *)CBaseEntity::Create( "insect_swarm", trace.endpos, QAngle( 0, 0, 0 ), this );

			if( GetGroundEntity() && !GetGroundEntity()->IsWorld() )
			{
				inferno->SetParent( GetGroundEntity() );
			}

			inferno->SetMaxFlames( 2 );
			inferno->StartBurning( trace.endpos, Vector( 0, 0, 1), vec3_origin );

			EmitSound( "SpitterZombie.Death" );
		}
		else if ( IsA( ZOMBIE_JOCKEY ) )
		{
			IGameEvent* event = gameeventmanager->CreateEvent( "jockey_killed" );
			if ( event )
			{
				CTerrorPlayer* pAttacker = ToTerrorPlayer( info.GetAttacker() );
				event->SetInt( "userid", GetUserID() );
				event->SetInt( "attacker", pAttacker ? pAttacker->GetUserID() : 0 );
				gameeventmanager->FireEvent( event );
			}			

			EmitSound( "JockeyZombie.Death" );
		}
		else
		{
			EmitSound( "Zombie.Die" );
			bSpecial = false;
		}

		if ( bSpecial )
		{
			TheDirector->OnInfectedKilled( this, info );
		}

		if ( bSpecial && TerrorGameRules()->IsWinterHolidayActive() && TerrorGameRules()->IsVersusMode() && !engine->IsDedicatedServerForXbox() )
		{
			if ( gpGlobals->serverCount != s_LastServerCount )
			{
				s_GiftDropTimer.Invalidate();
				s_LastServerCount = gpGlobals->serverCount;
			}

			if ( s_GiftDropTimer.IsElapsed() && ( RandomFloat() < z_holiday_gift_drop_chance.GetFloat() ) )
			{
				Vector vForward, vRight, vUp;
				AngleVectors( EyeAngles(), &vForward, &vRight, &vUp );
				CHolidayGift::Create( WorldSpaceCenter(), GetAbsAngles(), EyeAngles(), GetAbsVelocity(), this );
				s_GiftDropTimer.Start( RandomFloat( 45.f, 75.f ) );
			}
		}
	}

	// make sure we stop burning
	Extinguish();

	m_isIncapacitated = false;
	m_incapacitatedCause = NULL;
	m_incapacitatedTimer.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	if ( GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return;

	// We bleed in a way specific to who we are.  TraceBleed is what puts decals on walls.
	// Smokers don't call it since they just kind of poof smoke when shot.
	Vector bloodNormal = vecDir * -1;
	QAngle bloodAngles;
	VectorAngles( bloodNormal, bloodAngles );
	Vector vecVelocity = this->GetAbsVelocity();

	if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		DispatchParticleEffect( "blood_impact_survivor_01", ptr->endpos, vecVelocity, bloodAngles );
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		switch( GetClass() )
		{
		case ZOMBIE_SMOKER:
			DispatchParticleEffect( "blood_impact_smoker_01", ptr->endpos, vecVelocity, bloodAngles );
			break;
		case ZOMBIE_TANK:
			TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );
			if ( ZombieHulkHasSpecialBlood.GetBool() )
				DispatchParticleEffect( "blood_impact_tank_01", ptr->endpos, vecVelocity, bloodAngles );
			else
				DispatchParticleEffect( "blood_impact_infected_01", ptr->endpos, vecVelocity, bloodAngles );
			break;
		case ZOMBIE_HUNTER:
			TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );
			DispatchParticleEffect( "blood_impact_hunter_01", ptr->endpos, vecVelocity, bloodAngles );
			break;
		case ZOMBIE_BOOMER:
			TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );
			DispatchParticleEffect( "blood_impact_boomer_01", ptr->endpos, vecVelocity, bloodAngles );
			break;
		default:
			TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );
			DispatchParticleEffect( "blood_impact_infected_01", ptr->endpos, vecVelocity, bloodAngles );
			break;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Cough( CBasePlayer *coughCauser )	
{
	return Named::CTerrorPlayer_Cough.Invoke( [&]() -> void
	{
	if ( !IsOnASurvivorTeam() )
		return;

	// randomize so all players don't cough simultaneously
	if (!m_isCoughing)
	{
		m_isCoughing = true;

		float remainder = m_coughTimer.GetRemainingTime();
		if (remainder < 0.0f)
			remainder = 0.0f;

		m_coughTimer.Start( RandomFloat( remainder, 1.0f ) );
	}

	m_coughCloudPlayer = ToTerrorPlayer(coughCauser);
	m_coughCloudTimer.Start( 1.1f );	// These messages come at 1.0 seconds from ZombieManager::StartFrame
	}, this, coughCauser );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::DeathSound( const CTakeDamageInfo &info )
{
	if ( IsOnASurvivorTeam() )
	{
		Speak( "PlayerDeath" );	// Not SpeakIfAllowed, because we're already dead.  Force us to speak.
	}
	else
	{
		// Zombie death sounds are part of Event_Killed, where it switches based on Class.
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::VPhysicsShadowUpdate( IPhysicsObject *pPhysics )
{
	if ( IsIncapacitated() )
		return;

	BaseClass::VPhysicsShadowUpdate( pPhysics );
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	// only 4 survivors, so just send them across
	if ( GetTeamNumber() == TEAM_SURVIVOR )
		return FL_EDICT_ALWAYS;

	if ( GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return FL_EDICT_ALWAYS;

	// need to send hunters, so their pounce sounds can be attached to them properly
	if ( IsA( ZOMBIE_HUNTER ) && IsAlive() && !IsGhost() )
		return FL_EDICT_ALWAYS;

	// Need to send zombies during the load transitioning time, so everybody can see their stats during the load.
	// These are both just flag checks.
	if ( GetTeamNumber() == TEAM_ZOMBIE && ( !TheDirector->HasAnySurvivorLeftSafeArea() || TheDirector->IsInTransition() ) )
		return FL_EDICT_ALWAYS;

	return BaseClass::ShouldTransmit(pInfo);
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateAddonBits( void )
{
	if ( !IsOnASurvivorTeam() )
	{
		m_iAddonBits = 0;
		return;
	}

	CTerrorWeapon *currentWeapon = GetActiveTerrorWeapon();

	// put hidden weapons on the back, except for backpack items.
	int iCurrentSlot = ( currentWeapon ) ? currentWeapon->GetSlot() : -1;
	if ( GetPlayerAnimState()->ShouldHideWeapon() && iCurrentSlot != WEAPON_SLOT_FIRSTAID )
	{
		currentWeapon = NULL;
	}

	if ( currentWeapon && !currentWeapon->IsWeaponVisible() )
	{
		currentWeapon = NULL;
	}

	int iNewAddonBits = 0;

	// Weapon addons, send the array of weapons
	for ( int iSlot=WEAPON_SLOT_FIRST; iSlot<WEAPON_SLOT_LAST; iSlot++ )
	{
		CTerrorWeapon *pWeapon = assert_cast< CTerrorWeapon * >( Weapon_GetSlot( iSlot ) );

		// We don't show an addon model for the current weapon
		if ( !pWeapon || pWeapon == currentWeapon )
		{
			m_AddonModelWeaponIDs.Set( iSlot, WEAPON_NONE );
			continue;
		}

		CSWeaponID weaponID = pWeapon->GetWeaponID();

		Assert( !( weaponID & ADDON_MODEL_MELEE_FLAG ) );	// If we get this, we've used too many bits and we're hitting the melee weapon flag

		if ( weaponID == WEAPON_MELEE )
		{
			CTerrorMeleeWeapon *pMeleeWeapon = ToTerrorMeleeWeapon( pWeapon );
			if ( pMeleeWeapon )
			{
				MELEE_WEAPON_INFO_HANDLE hWeaponInfo = pMeleeWeapon->GetMeleeWeaponInfoHandle();
				m_AddonModelWeaponIDs.Set( iSlot, ( hWeaponInfo | ADDON_MODEL_MELEE_FLAG ) );
			}
		}
		else
		{
			m_AddonModelWeaponIDs.Set( iSlot, weaponID );
		}

		iNewAddonBits |= (1<<iSlot);
	}

	// Custom addons
	if ( IsTongueVictim() )
	{
		iNewAddonBits |= (1<<TERROR_ADDON_TONGUE);
	}
	else if ( IsAlive() && GetTeamNumber() == TEAM_SURVIVOR && TheDirector->GetScriptValue( "GasCansOnBacks", 0 ) )
	{
		iNewAddonBits |= (1<<TERROR_ADDON_C4_GASCAN);

		// remove any other things that would go on the back
		iNewAddonBits &= ~(1<<WEAPON_SLOT_FIRSTAID);
		m_AddonModelWeaponIDs.Set( WEAPON_SLOT_FIRSTAID, WEAPON_NONE );
	}

	if ( currentWeapon && currentWeapon->GetWeaponID() == WEAPON_DEFIBRILLATOR )
	{
		iNewAddonBits |= (1<<TERROR_ADDON_HALF_DEFIBRILLATOR);
	}

	m_iAddonBits = iNewAddonBits;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateRadar( void )
{
}


//--------------------------------------------------------------------------------------------------------
class PreferredPossessorScan
{
public:
	PreferredPossessorScan( ZombieClassType zombieClass )
	{
		m_zombieClass = zombieClass;
		m_best = NULL;
		m_waitTime = 0.0f;
	}
	
	bool operator() ( CBasePlayer *basePlayer )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)basePlayer;
		
		if (player->GetTeamNumber() != TEAM_ZOMBIE || player->IsBot())
			return true;
			
		if (player->GetTimeSinceWasClass( m_zombieClass ) > m_waitTime)
		{
			m_best = player;
			m_waitTime = player->GetTimeSinceWasClass( m_zombieClass );
		}
		
		return true;
	}
	
	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_best;
	}
	
	ZombieClassType m_zombieClass;
	CTerrorPlayer *m_best;
	float m_waitTime;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Find an AI zombie that can be taken over by us
 */
class AvailableZombieScan
{
public:
	AvailableZombieScan( CTerrorPlayer *me )
	{
		m_me = me;
		m_zombie = NULL;
	}

	bool operator() ( CBasePlayer *basePlayer )
	{
		CTerrorPlayer *newZombie = (CTerrorPlayer *)basePlayer;

		if (newZombie->GetTeamNumber() == TEAM_ZOMBIE && newZombie->IsAlive() && newZombie->IsBot())
		{
			// Don't select zombies that are in the air.  They are probably doing a roof swarm, so we
			// should wait until they land or we'll end up falling.
			if ( !FBitSet( newZombie->GetFlags(), FL_ONGROUND) )
			{
				return true; // Keep looking.
			}
			
			// players dead or alive can upgrade to a Hulk
			if (newZombie->IsA( ZOMBIE_TANK ))
			{
				m_zombie = newZombie;
			}
		}

		return true;
	}

	CTerrorPlayer *m_me;
	CTerrorPlayer *m_zombie;
};


class AvailableHeroScan
{
public:
	AvailableHeroScan( CTerrorPlayer *me, float flDist )
	{
		m_pMe = me;
		m_pHero = NULL;
		m_flClosestDistSqr = m_flDistSqr = Square( flDist );
	}

	bool operator() ( CTerrorPlayer *pPlayer )
	{
		// Filter out everyone who CAN'T help us.
		if( !pPlayer->IsBot() )
			return true;

		if( m_pMe == pPlayer )
			return true;

		if( pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if( pPlayer->IsIncapacitated() || pPlayer->IsDominatedBySpecialInfected() || pPlayer->IsIT() )
			return true;

		// Get the nearest remaining candidate - later - consider health
		float flDistSqr = pPlayer->GetAbsOrigin().DistToSqr( m_pMe->GetAbsOrigin() );
		if( flDistSqr < m_flClosestDistSqr )
		{
			m_flClosestDistSqr = flDistSqr;
			m_pHero = pPlayer;
		}

		return true;
	}

	CTerrorPlayer	*m_pMe;
	CTerrorPlayer	*m_pHero;
	float			m_flDistSqr;
	float			m_flClosestDistSqr;
};

class AnyHumansInTroubleScan
{
public:
	AnyHumansInTroubleScan()	{ m_bAnyHumansInTrouble = false; }

	bool operator () ( CTerrorPlayer *pPlayer )
	{
		if( !pPlayer->IsBot() && pPlayer->IsAlive() && ( pPlayer->IsIncapacitated() || pPlayer->IsHangingFromLedge() || pPlayer->IsDominatedBySpecialInfected() ) )
		{
			m_bAnyHumansInTrouble = true;
			return false;
		}

		return true;
	}

	bool m_bAnyHumansInTrouble;
};

//--------------------------------------------------------------------------------------------------------
// Whenever something awful happens to a human player in a game with multiple survivorbots, we make an
// attempt to select a survivorbot that should be 'heroic', and that means that they'll be a bit more
// reckless in order to help the human player out of danger. At the very least, this means that a bot will
// be much more responsive. 
//
// Returns a pointer to this new hero.
//
// NOTE: It is acceptible to leave this function without choosing a heroic bot.
//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::ElectHeroicSurvivorBot()
{
	if( IsBot() )
	{
		// It's OK for a bot to elect a hero, but only if no humans are in trouble.
		AnyHumansInTroubleScan troubleScan;
		ForEachSurvivor( troubleScan );

		if( troubleScan.m_bAnyHumansInTrouble )
		{
			// At least one human is incapped, dominated or ledge-hanging. Don't 
			// elect a hero- let the bots concentrate on the human player.
			return NULL;
		}
	}

	// Find the nearest survivorbot and make them heroic for a little while.
	AvailableHeroScan heroScan( this, 1800.0f );

	ForEachSurvivor( heroScan );

	if( heroScan.m_pHero != NULL )
	{
		heroScan.m_pHero->BecomeHeroic( 20.0f );
		return heroScan.m_pHero;
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsBeingHeroic() const
{
	Assert( IsOnASurvivorTeam() );

	if( m_heroismTimer.HasStarted() && !m_heroismTimer.IsElapsed() )
	{
		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
// Being heroic is a state for bots wherein they will be less conservative when trying to help a human 
// player. The goal is to try to safely boost the survivorbots' apparent response to the troubled human
// player. (i.e., cut down on situations where bots do not seem to help)
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::BecomeHeroic( float flDuration ) 
{
	assert( IsOnASurvivorTeam() );
	m_heroismTimer.Start( flDuration );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::GoAwayFromKeyboard( void )
{
	SurvivorCharacterType character = GetCharacter();
	HandleCommand_JoinTeam( TEAM_SPECTATOR );

	SurvivorBot *bot = dynamic_cast< SurvivorBot * >(GetPlayerByCharacter(character));
	if ( bot )
	{
		bot->SetHumanSpectator( this );
		SetObserverTarget( bot );
		if ( GetObserverMode() == OBS_MODE_ROAMING )
		{
			SetObserverMode( OBS_MODE_CHASE );
		}

		KeyValues *data = new KeyValues("data");
		data->SetInt( "character", character );
		ShowViewPortPanel( PANEL_TAKEOVER_SURVIVOR_BAR, true, data );
		data->deleteThis();
	}

	// Send the 'player_afk' event 
	IGameEvent * event = gameeventmanager->CreateEvent( "player_afk" );
	if( event )
	{
		event->SetInt( "player", GetUserID() );
		gameeventmanager->FireEvent( event );
	}			

	m_GoAFKTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Input_GoAwayFromKeyboard( void )
{
	// AFK players are not allowed with human zombies
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
		return;

	// This is either coming from the menu item "Take a Break" being selected, controller disconnect on the 
	// 360 or the console directly.  We need to make sure that this case won't boot us from a dedicated server.
	int nSurvivorCount = UTIL_HumansOnTeam( TEAM_SURVIVOR, false );
	int nZombieCount = UTIL_HumansOnTeam( TEAM_ZOMBIE, false );
	if ( nSurvivorCount == 1 && nZombieCount == 0 && GetTeamNumber() == TEAM_SURVIVOR )
		return;

	// Pretend that we haven't moved for a long time and route through the normal rules
	m_flLastMovement = gpGlobals->curtime - DirectorAFKTimeout.GetFloat() - 1.0f;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsAwayFromKeyboard( void ) const
{
	float KickInterval = DirectorAFKTimeout.GetFloat();
	if ( KickInterval != 0.0f && !IsBot() )
	{
		// If we're AFK and switched to spec, the bot sims at a slightly older curtime, so he won't see us as AFK without a fudge factor.
		if ( GetTeamNumber() == TEAM_SPECTATOR )
		{
			KickInterval -= 1.0f;
		}

		if ( m_flLastMovement + KickInterval < gpGlobals->curtime && !nav_edit.GetBool() )
		{
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PreThink( void )
{
	auto original = [&]() -> void
	{
	UpdateZombieClassState();

	BaseClass::PreThink();

	if ( GetLastKnownArea() && ZombieShowLastArea.GetBool() && IsAlive() )
	{
		NDebugOverlay::Line( GetAbsOrigin(), GetLastKnownArea()->GetCenter(), 0, 255, 0, true, 0.1f );
	}

	if ( SurvivorDebugInCombat.GetBool() )
	{
		if ( IsInCombat() )
		{
			NDebugOverlay::Circle( EyePosition(), 10.0f, 255, 0, 0, 255, true, 0.1f );
		}
	}

	if ( !IsBot() )
	{
		if ( m_GoAFKTimer.HasStarted() && m_GoAFKTimer.IsElapsed() )
		{
			GoAwayFromKeyboard();
		}
		else if ( !CTerrorGameRules::HasPlayerControlledZombies() && !TheDirector->IsFinaleEscapeInProgress() && !TheDirector->IsFinaleWon() )
		{
			if ( IsAwayFromKeyboard() && GetTeamNumber() == TEAM_SURVIVOR && IsAlive() )
			{
				bool isAbleToBeKicked = DirectorAFKTimeout.GetInt() < 0 ||		// Allow negative afk values to force listenserver hosts to spec for bug testing
										( !TheDirector->NoSurvivorBots() && UTIL_HumansOnTeam( TEAM_SURVIVOR, true ) > 1 );

				if ( isAbleToBeKicked )
				{
					UTIL_ClientPrintAll( HUD_PRINTTALK, "#L4D_idle_spectator", GetPlayerName() );

					GoAwayFromKeyboard();
				}
			}
		}
	}

	if ( IsAlive() )
	{
		bool wasOnLadder = GetMoveType() == MOVETYPE_LADDER;
		if ( wasOnLadder && !g_Zone.KeepLadderGrip && ( m_nButtons & ( IN_ATTACK | IN_ATTACK2 ) ) != 0 )
		{
			// Let go of ladders to shoot/bash if we're close to the ground
			trace_t trace;
			const float LadderShootHeight = 100.0f;
			UTIL_TraceEntity( this, GetAbsOrigin(), GetAbsOrigin() + Vector( 0, 0, -LadderShootHeight ), PlayerSolidMask(), &trace );
			if ( trace.DidHit() && trace.plane.normal.z > 0.7f )
			{
				SetMoveType( MOVETYPE_WALK );

				// Clear the buttons before equipping a weapon, so we don't have to release the button to shoot
				m_nButtons &= (~(IN_ATTACK|IN_ATTACK2));
				UpdateWeaponEquipage();
			}
		}
	}

	if ( m_flFlashLightResetTimer > 0.0f && m_flFlashLightResetTimer <= gpGlobals->curtime )
	{
		if ( IsOnASurvivorTeam() )
		{
			FlashlightTurnOn();
		}
		else
		{
			AddEffects( EF_DIMLIGHT );
		}

		m_flFlashLightResetTimer = 0.0f;
	}
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_PreThink, { this }, original );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InhibitCalm( float seconds )
{
	if ( m_calmInhibit.HasStarted() && m_calmInhibit.GetRemainingTime() > seconds )
	{
		return;
	}

	m_calmInhibit.Start( seconds );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateRangeCull( void )
{
	//
	// Range-cull PZs
	//	
	const float minAliveTime = 1.0f;		// dont cull fresh enemies for this long

	if ( GetTeamNumber() != TEAM_ZOMBIE || 
		!IsAlive() ||
		IsMarkedForDeletion() ||
		GetAliveDuration() < minAliveTime ||
		IsA( ZOMBIE_TANK ) ||
		IsOnFire() )
	{
		CancelRangeCull();
		return;
	}

	// if zombie is potentially visible, don't cull
	TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
	if ( area && area->IsPotentiallyVisibleToSurvivorTeam() )
	{
		CancelRangeCull();
		return;
	}

	// find the survivor closest to this infected		
	ClosestPlayerScan closestSurvivor( GetAbsOrigin(), TEAM_SURVIVOR );
	ForEachPlayer( closestSurvivor );

	if ( closestSurvivor.m_close == NULL )
	{
		// No survivors yet - you are safe
		CancelRangeCull();
		return;
	}

	TerrorNavArea *survivorArea = (TerrorNavArea *)closestSurvivor.m_close->GetLastKnownArea();
	TerrorNavArea *pzArea = (TerrorNavArea *)GetLastKnownArea();

	// we use straight up distance first instead of just flow distance 
	// since there may be one-way paths between us		

	// simple range check (assuming we're behind in flow distance
	float discardRange = TheDirector->GetZombieDiscardRange();
	bool shouldRangeCull = closestSurvivor.IsFartherThan( discardRange );
	if ( !shouldRangeCull && !IsA( ZOMBIE_TANK ) )
	{
		const float MinOutOfSightTime = 5.0f;
		if ( GetTimeSinceVisibleToThreat() > MinOutOfSightTime && closestSurvivor.IsFartherThan( ZombieDiscardMinRange.GetFloat() ) )
		{
			// check flow distance also for the opt-in version
			if ( GetFlowDistance() >= 0 )
			{
				CTerrorPlayer *survivor = ToTerrorPlayer( closestSurvivor.GetPlayer() );
				if ( survivor )
				{
					float flowDelta = fabs( GetFlowDistance() - survivor->GetFlowDistance() );
					if ( flowDelta > discardRange )
					{
						shouldRangeCull = true;
					}
				}
			}
		}
	}
	if ( survivorArea && pzArea && survivorArea->GetFlowDistance() < pzArea->GetFlowDistance() )
	{
		shouldRangeCull = false;
	}

	if ( shouldRangeCull )
	{
		// out of range
		StartRangeCull();
	}
	else
	{
		// back in range
		CancelRangeCull();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateTonemapController( void )
{
	for ( int i=m_hTriggerTonemapList.Count()-1; i>=0; --i )
	{
		if ( m_hTriggerTonemapList[i].Get() == NULL )
		{
			m_hTriggerTonemapList.Remove( i );
		}
	}

	if ( !IsAlive() && GetObserverTarget() != NULL && GetObserverTarget()->IsPlayer() )
	{
		m_hTonemapController = ToBasePlayer( GetObserverTarget() )->GetTonemapController();
		return;
	}
	else if ( IsGhost() )
	{
		for ( int i=0; i<m_hTriggerTonemapList.Count(); ++i )
		{
			CBaseEntity *controller = m_hTriggerTonemapList[i].Get()->GetTonemapController();
			if ( controller && controller->ClassMatches( "env_tonemap_controller_ghost" ) )
			{
				m_hTonemapController = controller;
				return;
			}
		}

		m_hTonemapController = TheTonemapSystem()->GetMasterGhostTonemapController();
		return;
	}
	else if ( IsAlive() && GetTeamNumber() == TEAM_ZOMBIE )
	{
		for ( int i=0; i<m_hTriggerTonemapList.Count(); ++i )
		{
			CBaseEntity *controller = m_hTriggerTonemapList[i].Get()->GetTonemapController();
			if ( controller && controller->ClassMatches( "env_tonemap_controller_infected" ) )
			{
				m_hTonemapController = controller;
				return;
			}
		}

		m_hTonemapController = TheTonemapSystem()->GetMasterInfectedTonemapController();
		return;
	}
	else if ( IsAlive() )
	{
		for ( int i=0; i<m_hTriggerTonemapList.Count(); ++i )
		{
			CBaseEntity *controller = m_hTriggerTonemapList[i].Get()->GetTonemapController();
			if ( controller && controller->ClassMatches( "env_tonemap_controller" ) )
			{
				m_hTonemapController = controller;
				return;
			}
		}
	}

	m_hTonemapController = TheTonemapSystem()->GetMasterTonemapController();
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::ShouldPostThink( void )
{
	if ( tp_schedule_post_think.GetBool() )
	{
		static int iFrameLastScheduledPostThink;
		int i;
		if ( iFrameLastScheduledPostThink != gpGlobals->framecount )
		{
			iFrameLastScheduledPostThink = gpGlobals->framecount;

			int tickInterval = TIME_TO_TICKS( .1 );
			float timeInterval = TICKS_TO_TIME( tickInterval );
			int numToRun = ceilf( (float)( g_nTerrorPlayers ) / (float)tickInterval );

			// Run a ticks worth
			for ( i = g_TerrorPlayerPostThinkQueue.Head(); numToRun && i != g_TerrorPlayerPostThinkQueue.InvalidIndex(); i = g_TerrorPlayerPostThinkQueue.Next( i ) )
			{
				numToRun--;
				g_TerrorPlayerPostThinkQueue[i]->m_bDoPostThink = true;

			}

			// Prevent starvation
			for ( ; i != g_TerrorPlayerPostThinkQueue.InvalidIndex(); i = g_TerrorPlayerPostThinkQueue.Next( i ) )
			{
				if ( gpGlobals->curtime - g_TerrorPlayerPostThinkQueue[i]->m_flLastPostThink > timeInterval * 2 )
				{
					//Msg( "%d: (%x) [force] %s\n", gpGlobals->tickcount, g_TerrorPlayerPostThinkQueue[i], g_TerrorPlayerPostThinkQueue[i]->GetCharacterDisplayName() );
					g_TerrorPlayerPostThinkQueue[i]->m_bDoPostThink = true;
				}
				else
				{
					break;
				}
			}
		}

		if ( m_bDoPostThink )
		{
			//Msg( "%d: (%x) [go!] %s\n", gpGlobals->tickcount, this, GetCharacterDisplayName() );
			m_flLastPostThink = gpGlobals->curtime;
			m_bDoPostThink = false;
			g_TerrorPlayerPostThinkQueue.LinkToTail( g_TerrorPlayerPostThinkQueue.Find( this ) );
			return true;
		}

		//Msg( "%d: (%x) [pass] %s\n", gpGlobals->tickcount, this, GetCharacterDisplayName() );
		return false;
	}

	return true;
}

void CTerrorPlayer::PostThink( void ) RESTRICT
{
	auto original = [&]() -> void
	{
	VPROF_BUDGET( "CTerrorPlayer::PostThink", "ZombieExpensive" );

	int iTeamNumber = GetTeamNumber(); // my team number. GetTeamNumber() is a virtual func, 
									   // so better to save this off than call the func many times.

	int iMyTick = GetCharacter() % NUM_SURVIVOR_CHARACTERS;	// move l4d1 survivors into [0,3]

	if ( m_pEnteredArea && IsAlive() && IsOnASurvivorTeam() && ( gpGlobals->tickcount % NUM_SURVIVOR_CHARACTERS == iMyTick ) )
	{
		UpdateActiveSet( m_pEnteredArea, m_pLeftArea );
		m_pEnteredArea =  m_pLeftArea = NULL;
	}

	// These need to happen every frame, not at the normal post-think frequency.  If they only
	// happens periodically we get choppy interpolation.
	UpdatePound();
	UpdateCarryingSomeone();
	UpdateLeap();

	m_customAbility.GetForModify();

	if ( !ShouldPostThink() )
	{
		BaseClass::PostThink();
		return;
	}
	m_holdingObject = IsHoldingEntity( NULL );

	UpdatePendingDeafenEffects();
	UpdateSpitterVictimStatus();
	UpdateZombieSounds();
	DecayLineOfScrimmage();
	UpdateStagger();
	UpdatePounce();
	UpdateDraggingSomeone();
	UpdateBeingDragged();
	UpdateFXVolume();
	UpdateSoundPropagation();
	UpdateWeaponEquipage();
	UpdateCommonDPSMeter();

	if ( IsAdrenalineActive() )
	{
		UpdateAdrenaline();
	}

	if ( IsHangingFromLedge() && IsLedgeHangGroundCheckTimerElapsed() )
	{
		UpdateLedgeHang();
		StartLedgeHangGroundCheckTimer( );
	}

	if ( m_getUpFromDefibTimer.HasStarted() )
	{
		UpdateDefibrillatorGetUp();
	}

	// Update our client-side intensity
    m_clientIntensity = (int)(100 * m_intensity.GetCurrent());

	// Compute some variables that I will use again and again.
	TerrorNavArea * const area  = (TerrorNavArea *)GetLastKnownArea();

	if ( IsAlive() )
	{
		VPROF( "CTerrorPlayer::PostThink (Update 1)" );

		UpdateBloodSpatters();
		UpdateBeingOnFire();

		// Cvar print
		if ( nav_show_light_intensity.GetInt() == entindex() && !engine->IsDedicatedServer() )
		{
			const CNavArea *area = GetLastKnownArea();
			if ( area )
			{
				int line = 20;
				float navIntensity = area->GetLightIntensity( GetAbsOrigin() );
				engine->Con_NPrintf( line++, "%s: nav intensity: %f", GetPlayerName(), navIntensity );
			}
		}

		// Update last time alive
		m_lastTimeAlive = gpGlobals->curtime;

		// Update whether in mission start area
		if ( m_isInMissionStartArea && ( !area || !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) ) )
		{
			m_isInMissionStartArea = false;
		}

		UpdateWeaponEquipage();
		UpdateSpeechFriendlyFire();

		// Expire vomit if time elapsed
		if ( m_vomitTimer.IsElapsed() && m_vomitingPlayer.Get() != NULL )
		{
			m_vomitingPlayer = NULL;
		}

		UpdateTrackingWhoPushedMeOffALedge();
		UpdateFallingFromLedge();
		UpdateHangingFromTongue();

		UpdateIncapacitatedAndRevival();
		UpdateImpendingCull();
		// Incaps can bleed out and die, and range cull can kill us, so we end our IsAlive() block here and check again
	}

	if ( IsAlive() )
	{
		VPROF( "CTerrorPlayer::PostThink (Update 2)" );

		// Update our "calm" anim state
		m_isCalm = UpdateCalmAnimState();

		// emit context-sensitive vocalizations
		m_vocalizer->Update();

		CheckEnemySightings();
		CheckFriendSightings();

		UpdateRunningSneakingExertionTimers();

		Assert( IsAlive() );
		if ( IsOnASurvivorTeam() )
		{
			// update emotional intensity tracker
			m_intensity.Update();

			UpdateSurvivorRespiration();
			UpdateSpeechIdle();

			UpdateSurvivorDebugDraws();
		}
		else if ( iTeamNumber == TEAM_ZOMBIE )
		{
			// update "played as class" timers
			UpdateTimeWasClass( GetClass(), gpGlobals->curtime );

			// We no longer jump in to random bot specials.  AvailableClass is the Director telling us that there is a class
			// instance waiting for exactly us.
			//			// update available class to possess			
			//			AvailableZombieScan zombieScan( this );
			//			ForEachPlayer( zombieScan );
			//
			//			// tell player that a zombie is available
			//			m_availableClass = (zombieScan.m_zombie) ? zombieScan.m_zombie->GetClass() : NUM_ZOMBIE_CLASSES;

			// Boomers make a distinctive noise when falling. Returns isAFallingBoomer.
			m_isFallingBoomer = UpdateZombieBoomerFallNoise();

			if ( IsIncapacitated() )
			{
				UpdateZombieIncapacitation();
				m_frustration = 0;
			} // end IsIncapacitated()
			else // is not incapacitated
			{
				UpdateZombieFrustration();
			}

			if ( IsA( ZOMBIE_TANK ) )
			{
				UpdateTankEffects();
			}

			UpdateZombieDebugDraws();
		}

		// update out-of-active-set timer
		if (area && area->IsInActiveSet())
		{
			// still in active set - re-start timer
			m_outsideActiveSetTimer.Start();
		}
	} // IsAlive()

	UpdateNoiseLevel();
	UpdateGameEventsForBeingIT();

	// CAB: Healing Gnome needs to heal player.
	UpdateHealingGnome();	

	if ( iTeamNumber == TEAM_SPECTATOR && WantsToPlay() )
	{
		UpdateSpectatorWantsToPlay();
	}

	m_music.Update();

	BaseClass::PostThink();

	UpdateAirMovementResponsibility();
	};
	ServerHooks::EntityCall( g_ServerGamePoints.m_Entities.m_PostThink, { this }, original );
}

//--------------------------------------------------------------------------------------------------------
void TE_PlayerAnimEvent( CBasePlayer *pPlayer, PlayerAnimEvent_t event, int nData );
void CTerrorPlayer::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	return Named::CTerrorPlayer_DoAnimationEvent.Invoke( [&]() -> void
	{
	if ( event == PLAYERANIMEVENT_COUNT )
		return;

	m_PlayerAnimState->DoAnimationEvent( event, nData );

	if ( event == PLAYERANIMEVENT_JUMP || event == PLAYERANIMEVENT_GESTURE )
	{
		TE_PlayerAnimEvent( this, event, nData );	// Send to any clients who can see this guy.
	}
	}, this, event, nData );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateZombieClassState()
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( m_tankHintTimer.HasStarted() && m_tankHintTimer.IsElapsed() )
	{
		m_tankHintTimer.Invalidate();
		if ( IsA( ZOMBIE_TANK ) && IsAlive() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "spawned_as_tank" );
			if ( event )
			{
				event->SetInt("userid", GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	if ( !m_zombieStateUpdateTimer.IsElapsed() )
		return;
	if ( !IsAlive() )
		return;

	if ( IsGhost() )
		return;

	m_zombieStateUpdateTimer.Start(0.25f);

	switch(GetClassState()) 
	{
	case ZOMBIE_STATE_NORMAL:
		{
			if (ZombieStateDebug.GetBool())
				engine->Con_NPrintf(12+entindex(), "Player %s, state normal.", GetPlayerName());

			if ( IsA( ZOMBIE_BOOMER ) )
			{
				// be noisy if we're lurking above
				CTerrorPlayer *victim = TheDirector->GetTacticalServices()->GetClosestSurvivor( this );
				if ( victim )
				{
					Vector to = victim->GetAbsOrigin() - GetAbsOrigin();
					to.NormalizeInPlace();

					if ( to.z < -0.7071f )
					{
						// we're above them
						SetClassState( ZOMBIE_STATE_ALERT );
					}
				}
			}

			if ( HasEverSeenThreat() && GetTimeSinceThreatSeen() < 1.0f )
			{
				SetClassState( ZOMBIE_STATE_ALERT );
			}
			break;
		}
		
	case ZOMBIE_STATE_ALERT:
		{
			if ( ZombieStateDebug.GetBool() )
				engine->Con_NPrintf(12+entindex(), "Player %s, state Alert.", GetPlayerName());

			if ( IsA( ZOMBIE_BOOMER ) )
			{
				// be noisy if we're lurking above
				CTerrorPlayer *victim = TheDirector->GetTacticalServices()->GetClosestSurvivor( this );
				if ( victim )
				{
					Vector to = victim->GetAbsOrigin() - GetAbsOrigin();
					to.NormalizeInPlace();

					if ( to.z < -0.7071f )
					{
						// we're still above them
						return;
					}
				}
			}


			if ( GetTimeSinceThreatSeen() > 5.0f )
			{
				SetClassState(ZOMBIE_STATE_NORMAL);
			}
			break;
		}
	case ZOMBIE_STATE_ENGAGED:
		{
			float engagedTimeout = 25.0f;

			if (ZombieStateDebug.GetBool())
				engine->Con_NPrintf(12+entindex(), "Player %s, state ENGAGED.", GetPlayerName());

			if ( GetTimeSinceThreatSeen() > engagedTimeout )
			{
				SetClassState(ZOMBIE_STATE_NORMAL);
			}
			break;
		}
	default:
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetClassState( ZombieClassStateType state ) 
{
	if ( m_zombieState == state )
		return;

	m_zombieState = state;
	m_zombieStateTime.Start();

	if ( m_zombieState == ZOMBIE_STATE_NORMAL )
		OnZombieStateNormal();
	else if ( m_zombieState == ZOMBIE_STATE_ALERT )
		OnZombieStateAlert();
	else if ( m_zombieState == ZOMBIE_STATE_ENGAGED )
		OnZombieStateEngaged();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnZombieStateNormal( void )
{
	if (ZombieStateDebug.GetBool())
		DevMsg("STATE: Player %s going normal.\n", GetPlayerName());
	ResetMaxSpeed();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnZombieStateAlert( void )
{
	if (ZombieStateDebug.GetBool())
		DevMsg("STATE: Player %s going Alert.\n", GetPlayerName());
	ResetMaxSpeed();
	if (IsA( ZOMBIE_TANK ))
	{
		if ( !IsIncapacitated() && !IsOnFire() )
		{
			Vocalize( "HulkZombie.Yell", RandomFloat( 3.0f, 5.0f ) );
		}
	} 
	else if (IsA( ZOMBIE_SMOKER ))
	{
		Vocalize( "SmokerZombie.Recognize", RandomFloat( 3.0f, 5.0f ) );
	}
	else if (IsA( ZOMBIE_CHARGER ))
	{
		Vocalize( "ChargerZombie.Recognize", RandomFloat( 3.0f, 5.0f ) );
	}
	else if (IsA( ZOMBIE_SPITTER ))
	{
		Vocalize( "SpitterZombie.Recognize", RandomFloat( 3.0f, 5.0f ) );
	}
	else if (IsA( ZOMBIE_BOOMER ))
	{
		Vocalize( "BoomerZombie.Rage", RandomFloat( 3.0f, 5.0f ) );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnZombieStateEngaged( void )
{
	if (ZombieStateDebug.GetBool())
		DevMsg("STATE: Player %s going ENGAGED.\n", GetPlayerName());
	ResetMaxSpeed();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Ignite( float flFlameLifetime, bool bNPCOnly, float flSize, bool bCalledByLevelDesigner )
{
	SetLastIgnitionCause( DMG_BURN );

	if ( IsOnFire() )
	{
		CEntityFlame *pFlame = dynamic_cast< CEntityFlame * >(GetEffectEntity());
		if ( pFlame )
		{
			float longestLifetime = MAX( pFlame->GetRemainingLife(), flFlameLifetime );
			pFlame->SetLifetime( longestLifetime );
		}
		return;
	}

	if ( !IsAlive() )
		return;

	if ( IsGhost() )
		return;

	CEntityFlame *pFlame = CEntityFlame::Create( this, flFlameLifetime, flSize );
	if (pFlame)
	{
		pFlame->SetAttacker( m_burningPlayer );
		pFlame->SetLifetime( flFlameLifetime );

		AddFlag( FL_ONFIRE );
		SetEffectEntity( pFlame );
	}


	m_OnIgnite.FireOutput( this, this );

	if ( GetTeamNumber() == TEAM_ZOMBIE && m_vocalizeTimer.IsElapsed() )
	{
		if ( IsA( ZOMBIE_TANK ) )
		{
			Vocalize( "HulkZombie.PainFire", 3.0f );
			m_breatheTimer.Start( 3.0f );
		}
		else
		{
			Vocalize( "Zombie.IgniteScream", 5.0f );
			m_breatheTimer.Start( 5.0f );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Extinguish( void )
{
	return Named::CTerrorPlayer_Extinguish.Invoke( [&]() -> void
	{
	bool wasOnFire = IsOnFire();
	BaseClass::Extinguish();
	if ( wasOnFire )
	{
		// delete any CEntityFlame children we might have
		CUtlVector<CBaseEntity *> childrenList;
		GetAllChildren( this, childrenList );
		if ( childrenList.Count() )
		{
			for ( int i = childrenList.Count()-1; i >= 0; --i )
			{
				CEntityFlame *flame = dynamic_cast< CEntityFlame * >( childrenList[i] );
				if ( flame )
				{
					UTIL_Remove( flame );
				}
			}
		}
	}

	CBaseEntity *effectEntity = GetEffectEntity();
	if ( effectEntity != NULL )
	{
		UTIL_Remove( effectEntity );
	}

	m_burningPlayer = NULL;
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CancelStagger( void )
{
	return Named::CTerrorPlayer_CancelStagger.Invoke( [&]() -> void
	{
	m_staggerTimer.Invalidate();
	m_staggerDir.Init();
	m_staggerDist = 0.0f;
	m_staggerStart.Init();

	GetPlayerAnimState()->DoAnimationEvent( PLAYERANIMEVENT_CANCELSTAGGER );

	CancelStun();
	}, this );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsStaggerTimerActive( void ) const
{
	return ( m_staggerTimer.HasStarted() && !m_staggerTimer.IsElapsed() );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CancelTug( void )
{
	m_tugTimer.Invalidate();
	m_tugDir.Init();
	m_tugDist = 0.0f;
	m_tugStart.Init();
	m_tugTarget = NULL;
}

//--------------------------------------------------------------------------------------------------------
// If !bHitWall, then we ran out of time and the charge ends by slamming the victim to the ground.
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnSlammedSurvivor( CTerrorPlayer *pVictim, bool bHitWall, bool bForceIncap )
{
	return Named::CTerrorPlayer_OnSlammedSurvivor.Invoke( [&]() -> void
	{
	// Damage and impact sound
	EmitSound( "ChargerZombie.ImpactHard" );
	float flDamage = 10.0f;

	switch( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		break;
	case DIFFICULTY_HARD:
		flDamage *= 1.5f;
		break;
	case DIFFICULTY_IMPOSSIBLE:
		flDamage *= 2.0f;
		break;
	}

	CTakeDamageInfo info( this, this, flDamage, DMG_CLUB );

	info.SetDamagePosition( pVictim->GetAbsOrigin() );

	if( bForceIncap )
	{
		info.AddDamageType( DMG_FORCE_INCAPACITATE );
	}

	pVictim->TakeDamage( info );

	if( bHitWall )
	{
		pVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_WALL );
	}
	else
	{
		pVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_GROUND );
		DoAnimationEvent( PLAYERANIMEVENT_CHARGER_SLAMMING_INTO_GROUND );
	}

	// Stagger the charger back to separate us.
	if( bHitWall )
	{
		Vector vecForward;
		GetVectors( &vecForward, NULL, NULL );
		Vector vecStaggerFrom = GetAbsOrigin() + vecForward * 12.0f;
		OnStunned( 0.0f );
		OnStaggered( NULL, &vecStaggerFrom );
		Vocalize( "ChargerZombie.Stagger" );
		// Tell the charger to start beating up on the survivor after staggering from impact
		QueuePummelVictim( pVictim, 0.75f );

		// Screenshake
		UTIL_ScreenShake( GetAbsOrigin(), 5, 150, 1.5, 120.0f, SHAKE_START );
	}
	else
	{
		// Tell the charger to start beating on the survivor in one second
		OnStunned( 1.0f );
		QueuePummelVictim( pVictim, 1.0f );
	}
	}, this, pVictim, bHitWall, bForceIncap );
}


//--------------------------------------------------------------------------------------------------------
class HitAnnouncement
{
public:
	HitAnnouncement( hit_announcement_t iType, CTerrorPlayer *attacker, CTerrorPlayer *target, CTerrorPlayer *assistingPlayer = NULL, bool sendToAll = false, int iExtraNum = 0 )
	{
		m_target = target;
		m_attacker = attacker;
		m_assistingPlayer = assistingPlayer;
		m_iType = iType;
		m_sendToAll = sendToAll;
		m_iExtraNum = iExtraNum;

		Assert( m_target );
		Assert( m_attacker );
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( !player )
			return true;

		if ( player->IsBot() )
			return true;

		if ( player->IsSplitScreenPlayer() )
		{
			// Since the loop is always ForeEachTerrorPlayer, we'll hit the host player.  In addition,
			//  since PZDmgMsg is a fullscreen hud panel, we only need to send the message once, so just
			//  skip the splitscreen players
			return true;
		}

		if ( !m_sendToAll && m_iType > LAST_DEATHMSG_ANNOUNCEMENT )
		{	
			// Only send the announcements to the right team
			if ( m_iType < FIRST_SURVIVOR_HIT_ANNOUNCEMENT && player->GetTeamNumber() != TEAM_ZOMBIE )
				return true;
			if ( m_iType >= FIRST_SURVIVOR_HIT_ANNOUNCEMENT && player->GetTeamNumber() != TEAM_SURVIVOR )
				return true;
		}

		if ( !m_attacker || !m_target )
			return true;

		CSingleUserRecipientFilter filter( player );
		filter.MakeReliable();
		UserMessageBegin( filter, "PZDmgMsg" );
			WRITE_BYTE( m_iType );
			WRITE_SHORT( m_attacker ? m_attacker->GetUserID() : 0 );
			WRITE_SHORT( m_target ? m_target->GetUserID() : 0 );
			WRITE_SHORT( m_assistingPlayer ? m_assistingPlayer->GetUserID() : 0 );
			WRITE_SHORT( m_iExtraNum );
		MessageEnd();
		return true;
	}

private:
	hit_announcement_t m_iType;
	CTerrorPlayer *m_target;
	CTerrorPlayer *m_attacker;
	CTerrorPlayer *m_assistingPlayer;
	int	 m_iExtraNum;
	bool m_sendToAll;
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SendGasCanDestroyMessage( void )
{
	HitAnnouncement announcement( HITANN_SCAVENGE_DESTROY_GASCAN, this, this, NULL, true );
	ForEachTerrorPlayer( announcement );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFriendlyFire( CTerrorPlayer *attacker, IGameEvent *event )
{
	const char *weaponName = event->GetString( "weapon", "" );
	if ( FStrEq( weaponName, "inferno" ) )
	{
		// don't make friendly-fire protests every second from burning up...
		return;
	}

	if ( !m_friendlyFireDelayTimer.HasStarted() )
	{
		// complain in the future, when the pain sound has played
		m_friendlyFireDelayTimer.Start( 0.5f );

		// also don't say Pain for a while to not stomp this FF message with more FF an instant later
		m_painSurpressionTimer.Start( 1.5f );

		// keep track of who attacked us
		m_friendlyFireAttacker = attacker->GetCharacter();

		m_friendlyFireDamageType = event->GetInt( "type" );
		V_strncpy( m_friendlyFireWeaponName, event->GetString( "weapon" ), sizeof( m_friendlyFireWeaponName ) );
	}

	if ( attacker && attacker->IsPlayer() && attacker->InSameTeam( this ) && GetDifficulty() >= DIFFICULTY_HARD )
	{
		HitAnnouncement announcement( L4D_HIT_ATTACK, attacker, this, NULL, true );
		ForEachTerrorPlayer( announcement );
	}
}

//--------------------------------------------------------------------------------------------------------
// Purpose: Determines if the damage is a result of us being hit by a physics object that 
// as hit by the tank. If so, credit the tank and play a stagger or knockdown animation
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ProcessDamageForTankPhysicsProjectile( const CTakeDamageInfo &info )
{
	if ( info.GetDamage() < 1.0f )
		return; // Nothing to do, there is no damage, or it has been prevented.

	if ( (info.GetDamageType() & DMG_CRUSH) != DMG_CRUSH )	// only physics damage 
		return;

	if ( !IsAlive() )
		return;

	if ( IsInvulnerable() )
		return;

	if ( IsIncapacitated() )
		return;

	if ( IsHangingFromLedge() )
		return;

	if ( IsFallingFromLedge() )
		return;

	if ( IsGettingUp() || IsBeingRevived() )
		return;

	if ( IsA( ZOMBIE_TANK ) )	// tanks are too tuff! (don't stumble from physics objects)
		return;

	CPhysicsProp *pProp = NULL;

	pProp = dynamic_cast<CPhysicsProp*>(info.GetAttacker());

	if ( NULL == pProp )
		pProp = dynamic_cast<CPhysicsProp*>(info.GetInflictor());

	if ( NULL == pProp )
		return;

	if ( !pProp->IsPotentialTankProjectile() )
		return;

	if ( !pProp->WasHitByTank() )
		return;



	// If the damage is equivalent to what a thrown rock would do, 
	// do a full knockdown
	if ( info.GetDamage() >= TheDirector->GetTankDamage(this) )
	{
		OnKnockedDown( CTerrorPlayer::KNOCKDOWN_TANK_ROCK );
	}
	// Otherwise, as long as it's non-trivial, play a stagger animation
	// (if its less than this, we should flinch, which is handled elsewhere)
	else if ( info.GetDamage() >= 10 )
	{
		const Vector vecStaggerFrom = info.GetDamagePosition();
		OnStaggered( pProp, &vecStaggerFrom );
	}


	// Try to figure out what tank hit this object into us, to give
	// him credit for the attack. 
	CTerrorPlayer *pAttackingTank = NULL;
	if ( CTerrorPlayer *pAttacker =  ToTerrorPlayer(info.GetAttacker()))
	{
		if ( pAttacker->GetTeamNumber() == TEAM_ZOMBIE && pAttacker->GetClass() == ZOMBIE_TANK )
		{
			pAttackingTank = pAttacker;
		}
	}

	if ( NULL == pAttackingTank )
	{
		if ( CTerrorPlayer *pAttacker = ToTerrorPlayer(pProp->HasPhysicsAttacker(2.0f)) )
		{
			if ( pAttacker->GetTeamNumber() == TEAM_ZOMBIE && pAttacker->GetClass() == ZOMBIE_TANK )
			{
				pAttackingTank = pAttacker;
			}
		}
	}



	if ( pAttackingTank )
	{
		pAttackingTank->OnAttackSuccess( this, false );
		pAttackingTank->ResetFrustrationLevel();
	}

}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnTakeDamageInternal( CTakeDamageInfo& info )
{
	if ( info.GetDamage() == 0.0f )
		return; // Nothing to do, there is no damage, or it has been prevented.

	// pipe bomb and grenade launcher explosions stun some players/infected
	if ( info.GetAttacker() && 
		 IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) &&
		 info.GetDamage() < GetHealth() + GetHealthBuffer() && 
		 ( info.GetDamageType() & DMG_BLAST ) &&
		 !IsIncapacitated() &&
		 ( ( ( info.GetDamageType() & DMG_EXPLODE_ON_IMPACT ) == 0 ) || !IsA( ZOMBIE_TANK ) )
		 )
	{
		float damageRatio = info.GetDamage() / ( info.GetMaxDamage() + 0.001f );

		if ( info.GetDamageCustom() == TERROR_DMG_CUSTOM_GRENADELAUNCHER )
		{
			// Tanks and chargers don't get stumbled by the grenade launcher
			if ( IsA( ZOMBIE_TANK ) || IsA( ZOMBIE_CHARGER ) )
			{
				damageRatio = 0.0f;
			}

			// don't stumble other players with grenade launcher, but stumble ourselves
			if ( IsOnASurvivorTeam() && info.GetAttacker() != this )
			{
				damageRatio = 0.0f;
			}
		}

		if ( damageRatio > 0.5f )
		{
			// close enough to the blast to stumble
			Vector staggerFrom = info.GetDamagePosition();
			OnStaggered( info.GetAttacker(), &staggerFrom );
		}
	}

	Infected *infected = info.GetInflictor() ? info.GetInflictor()->MyInfectedPointer() : NULL;
	if ( infected && infected->IsA( ZOMBIE_NORMAL ) )
	{
		bool bSlowedByHit = true;

		switch( GetTeamNumber() )
		{
		case TEAM_SURVIVOR:
		case TEAM_L4D1_SURVIVOR:
			if ( IsAdrenalineActive() || IsJockeyVictim() || ( IsBot() && TheDirector->GetScriptedEventManager()->IsGauntletFinale() ) )
				bSlowedByHit = false;
			break;

		case TEAM_ZOMBIE:
			if ( !IsIT() )
				bSlowedByHit = false;
			break;
		}

		// infected grab when they hit
		if ( bSlowedByHit )
		{
			m_flVelocityModifier = SurvivorDamageSpeedFactor.GetFloat();
		}
	}
	else
	{
		// damage didn't slow us
		m_flVelocityModifier = 1.0f;
	}

	// Brock H. - TR - 10/20/2009
	// Added support for normal physics objects to 
	// more correctly affect survivors when hit by the tank 
	// (staggers, knockdowns, frustration, etc)
	ProcessDamageForTankPhysicsProjectile( info );


	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		// fire doesn't slow us down much
		if ( info.GetDamageType() & DMG_BURN )
		{
			float fireSlowFactor = 0.8f;
			if ( CTerrorGameRules::HasPlayerControlledZombies() )
			{
				fireSlowFactor = 1.f;
			}

			if ( m_flVelocityModifier > fireSlowFactor )
			{
				m_flVelocityModifier = fireSlowFactor;
			}
		}
		else
		{
			//Don't do this if we are ducked.
			if ( IsA( ZOMBIE_TANK ) && info.GetInflictor() && !(GetFlags() & FL_DUCKING) )
			{
				const float minSlowFactor = 0.7f;

				// minigun damage slows Tank to slowest speed
				if ( info.GetAmmoType() == minigunBulletType )
				{
					const float minigunSlowFactor = 0.5f;
					if ( m_flVelocityModifier > minigunSlowFactor )
					{
						m_flVelocityModifier = minigunSlowFactor;
						DoAnimationEvent( GetFlinchEvent( info ) );
					}

					// Tank focuses his attacks (rocks) on the minigunner who is blasting him
					INextBot *tankBot = MyNextBotPointer();
					if ( tankBot )
					{
						tankBot->OnCommandAttack( info.GetAttacker() );
					}
				}
				else
				{
					// Tanks are slowed by damage based on range to attacker
					float range = ( info.GetInflictor()->GetAbsOrigin() - GetAbsOrigin() ).Length();
					float drag = TankMovementDrag( range );

					if ( drag >= 1.0f )
					{
						// close range - maximum slowdown
						if ( m_flVelocityModifier > minSlowFactor )
						{
							m_flVelocityModifier = minSlowFactor;
						}
					}
					else if ( drag > 0.0f )
					{
						// linearly ramp slowdown within range
						const float deltaSlowFactor = 1.0f - minSlowFactor;

						float factor = minSlowFactor + ( 1.0f - drag ) * deltaSlowFactor;

						if ( factor < m_flVelocityModifier )
						{
							m_flVelocityModifier = factor;
						}
					} // beyond max range, don't affect velocity
					//DevMsg( "Hulk velocity modifier is %.2f\n", m_flVelocityModifier.Get() );
				}
			}
			else if( !IsA( ZOMBIE_CHARGER ))
			{
				if ( ShouldDoLargeFlinch( LastHitGroup(), info.GetAttacker() ) )
				{
					if ( GetAbsVelocity().Length() < 300 )
					{
						m_flVelocityModifier = 0.65;
					}
				}
				else
				{
					m_flVelocityModifier = 0.5;
				}
			}
		}

		// player-controlled Hunters are fragile while Lunging and Pouncing
		if ( IsA( ZOMBIE_HUNTER ) && MyNextBotPointer() == NULL )
		{
			if ( IsAttemptingToPounce() || IsPouncing() )
			{
				if ( m_isAttemptingToPounce )
				{
					UTIL_LogPrintf( "%s took %d/%d damage while trying to pounce\n", GetPlayerName(), (int)info.GetDamage(), m_pounceHealth );
				}
				else
				{
					UTIL_LogPrintf( "%s took %d/%d damage while pounced\n", GetPlayerName(), (int)info.GetDamage(), m_pounceHealth );
				}
				m_pounceHealth -= info.GetDamage();
				if ( m_pounceHealth <= 0 )
				{
					// If we take a certain amount of damage while pouncing someone, then we let go and die.
					IGameEvent *event = gameeventmanager->CreateEvent( "pounce_stopped" );
					if ( event )
					{
						if ( ToTerrorPlayer( info.GetAttacker() ) )
							event->SetInt( "userid", ToTerrorPlayer( info.GetAttacker() )->GetUserID() );
						if ( GetPounceVictim() )
						{
							event->SetInt( "victim", GetPounceVictim()->GetUserID() );
						}
						else
						{
							event->SetInt( "victim", 0 );
						}

						gameeventmanager->FireEvent( event );
					}

					EmitSound( "HunterZombie.Pounce.Cancel" );
					OnPounceEnded();

					CTakeDamageInfo infoCopy = info;
					infoCopy.AddDamage( GetHealth() );
					TakeDamage( infoCopy );
				}
			}
			else if ( IsLunging() )
			{
				UTIL_LogPrintf( "%s took %d/%d damage while lunging\n", GetPlayerName(), (int)info.GetDamage(), m_pounceHealth );
				m_pounceHealth -= info.GetDamage();
				if ( m_pounceHealth <= 0 )
				{
					const float ShortStunDuration = 0.5f;
					OnStunned( ShortStunDuration );
				}
			}
		}
	}
	else// I am a survivor being hurt.  Give out the zombie points.
	{
		// award zombie attacker a hit

		// First figure out and award a point to the assist to this hit
		CBaseEntity *attacker = info.GetAttacker();
		if ( info.GetInflictor() && info.GetInflictor()->IsPlayer() )
		{
			CTerrorPlayer *inflictor = ToTerrorPlayer( info.GetInflictor() );
			if ( inflictor->GetTeamNumber() == TEAM_ZOMBIE && inflictor->GetClass() == ZOMBIE_BOOMER )
			{
				// For the purpose of granting zombie points only, the exploder is the one responsible.
				// The person who made the exploder explode has been shoehorned in to the attacker slot in
				// Event_Killed.  So for all other things that shoehorning will stand.
				attacker = inflictor;
			}
		}

		CTerrorPlayer *survivorImpairer = NULL;
		CTerrorPlayer *pusher = NULL;
		CTerrorPlayer *itSource = NULL;

		bool damageValidForPushAssist = false;
		bool damageValidForImpairmentAssist = true;
		if ( (info.GetDamageType() & DMG_FALL) || (info.GetDamageType() & DMG_BURN) )
		{
			damageValidForPushAssist = true;
		}
		if ( m_suppressAssistsTimer.GetRemainingTime() > 0.0f )
		{
			damageValidForPushAssist = false;
			damageValidForImpairmentAssist = false;
		}
		if ( info.GetDamageType() & DMG_POISON )
		{
			damageValidForPushAssist = false;
			damageValidForImpairmentAssist = false;
		}

		if ( m_pusher.Get() != NULL && m_pusher->IsPlayer() )
		{
			CTerrorPlayer *potentialPusher = (CTerrorPlayer *)m_pusher.Get();
			if ( damageValidForPushAssist && m_pushedTimer.GetRemainingTime() > 0.0f && potentialPusher && !potentialPusher->IsBot() )
			{
				pusher = potentialPusher;
				pusher->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );

				if ( info.GetDamageType() & DMG_BURN )
				{
					// Only give one credit for pushing in to fire
					m_suppressAssistsTimer.Start(m_pushedTimer.GetRemainingTime());
				}
			}
		}

		// Too frequent attacks will be ignored below, we may not want to record damage that won't 
		// actually register
		bool bAttackWillBeDiscarded = ( CheckAttackFrequency( info, false ) == 0 );

		// Assist credit is no longer exclusive to one zombie.
		// Basically try to give credit to any player that impairs
		// the players while they are taking damage.
		CTerrorPlayer *potentialCougher = m_coughCloudPlayer.Get();
		CTerrorPlayer *potentialVomiter = m_vomitingPlayer.Get();
		CTerrorPlayer *potentialChoker = m_tongueOwner.Get();
		CTerrorPlayer *potentialPouncer = GetPounceAttacker();
		CTerrorPlayer *potentialJockey = GetJockeyAttacker();

		if ( !bAttackWillBeDiscarded && damageValidForImpairmentAssist && !info.GetAttacker()->IsPlayer() )
		{
			if ( potentialChoker && !potentialChoker->IsBot() && potentialChoker != attacker && potentialChoker != pusher )
			{
				survivorImpairer = potentialChoker;
				survivorImpairer->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}

			if ( potentialPouncer && !potentialPouncer->IsBot() && potentialPouncer != attacker && potentialPouncer != pusher )
			{
				survivorImpairer = potentialPouncer;
				survivorImpairer->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}

			if ( potentialJockey && !potentialJockey->IsBot() && potentialJockey != attacker && potentialJockey != pusher )
			{
				survivorImpairer = potentialJockey;
				survivorImpairer->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}
		}		
		
		if ( damageValidForImpairmentAssist && m_coughCloudTimer.GetRemainingTime() > 0.0f && potentialCougher && !potentialCougher->IsBot() &&
			 potentialCougher != attacker && potentialCougher != pusher && !info.GetAttacker()->IsPlayer() )
		{
			survivorImpairer = potentialCougher;
			if ( !bAttackWillBeDiscarded )
			{
				survivorImpairer->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}

			if ( info.GetDamageType() & DMG_BURN )
			{
				// Only give one credit for them walking blind in to fire
				m_suppressAssistsTimer.Start(m_coughCloudTimer.GetRemainingTime());
			}
		}
		
		// However, a boomer will not get credit for both barfing and It-ifying.
		if ( damageValidForImpairmentAssist && m_vomitTimer.GetRemainingTime() > 0.0f && potentialVomiter && !potentialVomiter->IsBot() &&
			 potentialVomiter != attacker && potentialVomiter != pusher && !info.GetAttacker()->IsPlayer() )
		{
			survivorImpairer = potentialVomiter;

			if ( !bAttackWillBeDiscarded )
			{
				survivorImpairer->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}

			if ( info.GetDamage() >= GetHealth() + GetHealthBuffer() )
			{
				// The vomit scoring award would be too late to properly see death messages, so we'll send a special message ahead of time.
				// Oh, and this can be either incap or death, both will result from damage above health.
				IGameEvent *event = gameeventmanager->CreateEvent( "fatal_vomit" );
				if ( event )
				{
					event->SetInt( "userid", potentialVomiter->GetUserID() );
					event->SetInt( "victim", GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}

			if ( info.GetDamageType() & DMG_BURN )
			{
				// Only give one credit for them walking blind in to fire
				m_suppressAssistsTimer.Start(m_vomitTimer.GetRemainingTime());
			}
		}
		else if ( attacker && m_itTimer.GetRemainingTime() > 0.0f && m_itSource && !m_itSource->IsBot() && !info.GetAttacker()->IsPlayer() )
		{
			if ( info.GetDamage() >= GetHealth() + GetHealthBuffer() )
			{
				// The vomit scoring award would be too late to properly see death messages, so we'll send a special message ahead of time.
				// Oh, and this can be either incap or death, both will result from damage above health.
				IGameEvent *event = gameeventmanager->CreateEvent( "fatal_vomit" );
				if ( event )
				{
					event->SetInt( "userid", m_itSource->GetUserID() );
					event->SetInt( "victim", GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}

			itSource = m_itSource;
			if ( !bAttackWillBeDiscarded )
			{
				itSource->AddSurvivorDamage( info.GetDamage(), true, GetCharacter() );
			}
		}

		// No message if the attack is just going to be discarded.
		if ( bAttackWillBeDiscarded )
			return;

		// Now that the assist point has been earned, decide if a point for the attack itself is needed, and display the hit message
		CTerrorPlayer *terrorAttacker = ToTerrorPlayer(attacker);
		CBaseCombatCharacter *combatAttacker = ToBaseCombatCharacter(attacker);
		if ( combatAttacker )
		{
			// Attacker was a player or a bot
			bool validAttacker = true;
			if ( !terrorAttacker || terrorAttacker->IsBot() )
				validAttacker = false;

			if ( combatAttacker->GetTeamNumber() == TEAM_ZOMBIE && validAttacker )
			{
				if ( terrorAttacker )
				{
					terrorAttacker->AddSurvivorDamage( info.GetDamage(), false, GetCharacter() );
				}

				CTerrorPlayer *assistPlayer = survivorImpairer;
				if ( !assistPlayer )
				{
					// If no blinding assist, use the barf assist, unless the attacker is the barfer himself
					if ( itSource != terrorAttacker )
						assistPlayer = itSource;
				}

				if ( assistPlayer )
				{
					HitAnnouncement announcement( L4D_HIT_ASSIST_ATTACK, terrorAttacker, this, assistPlayer );
					ForEachTerrorPlayer( announcement );
				}
				else
				{
					HitAnnouncement announcement( L4D_HIT_ATTACK, terrorAttacker, this );
					ForEachTerrorPlayer( announcement );
				}
			}
			else if ( survivorImpairer )
			{
				HitAnnouncement announcement( L4D_HIT_ASSIST, survivorImpairer, this );
				ForEachTerrorPlayer( announcement );
			}
			else if ( itSource )
			{
				HitAnnouncement announcement( L4D_HIT_ASSIST, itSource, this );
				ForEachTerrorPlayer( announcement );
			}
			else if ( pusher )
			{
				HitAnnouncement announcement( L4D_HIT_ASSIST, pusher, this );
				ForEachTerrorPlayer( announcement );
			}

		}
		else if ( ( info.GetDamageType() & DMG_FALL ) )
		{
			if ( pusher )
			{
				if ( survivorImpairer )
				{
					HitAnnouncement announcement( L4D_HIT_PUSH_ASSIST_ATTACK, pusher, this, survivorImpairer );
					ForEachTerrorPlayer( announcement );
				}
				else
				{
					HitAnnouncement announcement( L4D_HIT_PUSH_ATTACK, pusher, this );
					ForEachTerrorPlayer( announcement );
				}
			}
			else if ( survivorImpairer )
			{
				HitAnnouncement announcement( L4D_HIT_ASSIST, survivorImpairer, this );
				ForEachTerrorPlayer( announcement );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::AllowDamage( const CTakeDamageInfo& info )
{
	if ( !IsAlive() )
		return false;

	if ( IsPlayingDeathAnim() && info.GetDamageType() != DMG_POISON )
		return false;

	if ( IsIncapacitated() && IsOnASurvivorTeam() && (info.GetDamageType() & DMG_BLAST) )
	{
		// Incaps are immune to boomer explosions
		CBaseEntity * pInflictor = info.GetInflictor();
		if ( ToTerrorPlayer(pInflictor) && ToTerrorPlayer(pInflictor)->IsA(ZOMBIE_BOOMER) )
		{
			return false;
		}
	}
	
	// See if we should consider incapacitating player based on this damage
	bool bIncap = false;
	// If a survivor is driven to 0 health + 0 pain pill health buffer,
	// put him back at a large value for the bleeding out time
	// NOTE: use (int) version of health buffer to prevent death by rounding!
	float flActualHealth = GetHealth();
	if ( IsGoingToDie() && !IsIncapacitated() )
	{
		// We have a fake health point that's going to be deducted later when calculating
		// the player's new health, and ultimately potential death. Therefore, we have to
		// deduct that point now before the incap check below, otherwise it's possible for
		// the player to get killed when he should have been incapacitated.
		flActualHealth -= 1;
	}

	if ( ( flActualHealth + (int)GetHealthBuffer() - m_lastDamageHealth <= 0 ) ||
	// DMG_FORCE_INCAPACITATE means instant incap regardless of remaining health
		( info.GetDamageType() & DMG_FORCE_INCAPACITATE ) )
	{
		bIncap = true;

		// Witches kill outright on IMPOSSIBLE & Realism mode (but not in EASY MODE)
		if ( GetDifficulty() == DIFFICULTY_IMPOSSIBLE || (ZombieWitchAlwaysKills.GetBool() && GetDifficulty() != DIFFICULTY_EASY) )
		{
			CBaseCombatCharacter *attacker = ToBaseCombatCharacter( info.GetAttacker() );
			if ( attacker && attacker->IsA( ZOMBIE_WITCH ) )
			{
				bIncap = false; 
			}
		}

		if( IsCarryVictim() && ( info.GetDamageType() & DMG_FORCE_INCAPACITATE ) )
		{
			// A Charger charged me off of something and forced an incap. Make it a flat 100 point award for the Charger.
			GetCarryAttacker()->AddSurvivorDamage( 100 - info.GetDamage(), false, GetCharacter() );
		}
	}

	if ( bIncap )
	{
		if ( IsOnASurvivorTeam() )
		{
			if ( !IsIncapacitated() && !m_isFallingFromLedge )
			{
				// For stats purposes, going incap consumes the remainder of our health
				int nRecordableIncapDamage = flActualHealth + GetHealthBuffer();

				if ( m_currentReviveCount < TheDirector->GetSurvivorMaxIncapacitatedCount() ) 
				{
					if ( !( m_lastDamageHealth >= SurvivorIncapacitatedMaxFallDamage.GetInt() &&(info.GetDamageType() & DMG_FALL) ) )
					{

						// Track the damage dealt...
						CCSPlayer *pPlayer = ToCSPlayer( info.GetAttacker() );
						if ( pPlayer )
						{
							// Record for the shooter
							pPlayer->RecordDamageGiven( GetPlayerName(), nRecordableIncapDamage );

							// And for the victim
							RecordDamageTaken( pPlayer->GetPlayerName(), nRecordableIncapDamage );
						}
						else
						{
							RecordDamageTaken( "world", nRecordableIncapDamage );
						}
						
						OnIncapacitatedAsSurvivor( info );
						return false;	// zombies got credit for the hit above, so we can just bail :)
					}
					else
					{
						IncapLog( "%s is dying instead of incapping because they fell too far.", this );
					}
				}
				else
				{
 					IncapLog( UTIL_VarArgs( "%s is dying instead of incapping because they have been revived %d times already.",
 											"%s", m_currentReviveCount.Get() ), this );

					if ( StartSurvivorDeathAnim( info ) )
					{
						// Track the damage dealt...
						CCSPlayer *pPlayer = ToCSPlayer( info.GetAttacker() );
						if ( pPlayer )
						{
							// Record for the shooter
							pPlayer->RecordDamageGiven( GetPlayerName(), nRecordableIncapDamage );

							// And for the victim
							RecordDamageTaken( pPlayer->GetPlayerName(), nRecordableIncapDamage );
						}
						else
						{
							RecordDamageTaken( "world", nRecordableIncapDamage );
						}
						return false;
					}

					// if we're supposed to be dying from too many incaps but we're not at zero health, force health to 0 so we actually die
					if ( GetHealth() + (int)GetHealthBuffer() - m_lastDamageHealth > 0 )
					{
						SetHealth( 0 );
					}
				}
			}
		}
		else if ( IsA( ZOMBIE_TANK ) && !IsIncapacitated() )
		{
			// Tanks need the incap state too, so they can enter a pre-dead stumbling state without being a Nextbot.
			OnIncapacitatedAsTank( info );
			return false;
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsInvulnerable( void ) const
{
	if ( IsGhost() )
		return true;

	return ( m_invulnerabilityTimer.HasStarted() && !m_invulnerabilityTimer.IsElapsed() );
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::OnTakeDamage( const CTakeDamageInfo &inputInfo )
{
	CTakeDamageInfo info = inputInfo;

	// L4D1 survivors are godly
	if ( GetTeamNumber() == TEAM_L4D1_SURVIVOR && IsBot() )
		return 0;

	// Ignore fall damage if instructed to do so by input
	if ( ( inputInfo.GetDamageType() & DMG_FALL ) && SuppressFallingDamage() )
	{
		// usually, we will reset the input flag after the first impact. However there is another input that
		// prevents this behavior.
		if ( m_bIgnoreFallDamageResetAfterImpact )
		{
			m_flTimeIgnoreFallDamage = 0;
		}
		return 0;
	}

	if ( inputInfo.GetDamageType() & DMG_STUMBLE )
	{
		// witches and commons are handled in Infected.cpp

		if ( GetTeamNumber() == TEAM_ZOMBIE && !IsA( ZOMBIE_TANK ) && !IsA( ZOMBIE_CHARGER ) )
		{
			OnStaggered( inputInfo.GetInflictor() );
		}
	}

	// DMG_EXPLODE_ON_IMPACT does extra to boomers
	if ( info.GetDamageType() & DMG_EXPLODE_ON_IMPACT && IsA( ZOMBIE_BOOMER ) )
	{
		// Do enough damage to pop the boomer
		info.AddDamage( GetHealth() );
	}

	// TERROR: damage from burning is scaled to last a specific duration
	if ( IsOnFire() )
	{
		if ( (info.GetDamageType() & DMG_BURN) && (info.GetDamageType() & DMG_DIRECT) )
		{
			int maxHealth = GetMaxHealth();
			float duration = ZombieBurningLifetime.GetFloat();
			float damage = maxHealth / duration * FLAME_DAMAGE_INTERVAL;
			damage = MAX( damage, 1.0f );

			if ( IsOnASurvivorTeam() )
			{
				damage = 0.0f;
			}
			else if ( IsA(ZOMBIE_TANK) )
			{
				// given the expected lifetime of a burning tank, calculate the amount of damage per FLAME_DAMAGE_INTERVAL
				duration = tank_burn_duration.GetFloat();

				if ( GetDifficulty() == DIFFICULTY_IMPOSSIBLE )
				{
					duration = tank_burn_duration_expert.GetFloat();
				}
				else if ( GetDifficulty() == DIFFICULTY_HARD )
				{
					duration = tank_burn_duration_hard.GetFloat();
				}

				damage = maxHealth / duration * FLAME_DAMAGE_INTERVAL;
				damage = MAX( damage, 1.0f );
			}

			info.SetDamage( damage );
		}
	}

	if ( info.GetDamageType() & DMG_BURN )
	{
		// fire damage may catch zombies on fire
		if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			m_burningPlayer = ToTerrorPlayer( info.GetAttacker() );

			// If this zombie is already burning and this ignition is coming from the flame effect entity,
			// then ignore the ignition - otherwise incendiary ammo flames will permanently ignite the zombie.
			bool bEffectDamage = IsOnFire() && GetEffectEntity() && GetEffectEntity() == info.GetInflictor();

			// Incendiary Ammo has a shorter lifespan
			if ( info.GetDamageType() & DMG_BULLET )
			{
				Ignite( incendiary_ammo_burn_time.GetFloat(), false );
				
				// Record this as incendiary ammo fire, so that nomal fire is allowed to stomp it in the next clause
				SetLastIgnitionCause( DMG_BULLET );
			}
			else if ( !IsOnFire() || ( GetLastIgnitionCause() == DMG_BULLET && !bEffectDamage ) )
			{
				Ignite( 9999.0f, false );
				CEntityFlame *pFireChild = dynamic_cast<CEntityFlame *>( GetEffectEntity() );
				if ( pFireChild )
				{
					pFireChild->SetDamageCustom( info.GetDamageCustom() );
				}
			}			
		}
		else if ( IsOnASurvivorTeam() )
		{
			if ( info.GetDamage() > 0 && (info.GetDamageType() & DMG_DIRECT) == 0 )	// if it's an external flame (not our own CEntityFlame), extend the duration
			{
				Ignite( 1.0f, false );

				if ( CTerrorGameRules::HasPlayerControlledZombies() )
				{
					// If this was an entity flame, don't take radius ( direct ) damage
					CEntityFlame *pFlame = dynamic_cast<CEntityFlame*>( info.GetAttacker() );
					if ( pFlame )
					{				
						info.SetDamage( 0 );
					}
				}
			}
		}
	}

	if ( IsOnASurvivorTeam() )
	{
		// No survivor harm after the finale is won
		if ( TheDirector->IsFinaleWon() || (GetPlayerPositionEntity() != NULL && GetPlayerPositionEntity() != this) )
		{
			return 0;
		}

		// @Note: this approach can't work. In L4D most damage is dealt in small amounts, and cs_player defeats the damage accumulator, with the net result that the actual
		//        reduction for any value not 1 is between 33 and 100% [10/4/2009 tom]
		// Adjust all damage done to survivors in Versus mode, except for witches
		if ( 0 && vs_survivor_damage_reduction.GetFloat() > 0.0f && TerrorGameRules()->IsVersusMode() )
		{
			CBaseCombatCharacter *pAttacker = ToBaseCombatCharacter( info.GetAttacker() );
			if ( pAttacker && pAttacker->GetTeamNumber() == TEAM_ZOMBIE && !pAttacker->IsA( ZOMBIE_WITCH ) )
			{
				info.ScaleDamage( vs_survivor_damage_reduction.GetFloat() );
			}
		}

		CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );
		if ( attackingPlayer && attackingPlayer->IsOnASurvivorTeam() )
		{
			if ( attackingPlayer != this && (IsPounceVictim() || IsTongueVictim() ) && (info.GetDamageType() & DMG_BURN) == 0 )
			{
				// No FF while pounced/choked
				return 0;
			}
		}
	}

	if ( IsGhost() && info.GetDamageCustom() == TERROR_DMG_CUSTOM_HURT_GHOSTS )
	{
		return BaseClass::OnTakeDamage( info );
	}

	// Temporary invulnerability
	if ( IsInvulnerable() && info.GetDamageType() != DMG_FALL )
	{
		return 0;
	}

	if ( IsGhost() )
	{
		CTriggerHurtGhost *pTriggerHurt = dynamic_cast < CTriggerHurtGhost * > ( info.GetInflictor() );

		if ( pTriggerHurt )
		{
			return BaseClass::OnTakeDamage( info );
		}

		return 0;
	}

	// If the godmode flag is set, they're escaping on the finale vehicle.  don't hurt them!
	if ( GetFlags() & FL_GODMODE )
	{
		return 0;
	}

	if ( god.GetBool() && IsOnASurvivorTeam() ) 
	{
		if ( god.GetInt() < 0 )
		{
			SetHealth( GetMaxHealth() );
			SetHealthBuffer( 0.0f );

			if ( !IsAlive() )
				return 0;

			if ( IsIncapacitated() )
			{
				OnRevived();
			}

			TakeHealth( GetMaxHealth(), DMG_GENERIC );
		}

		return 0;
	}

	if ( buddha.GetBool() && IsOnASurvivorTeam() && !IsIncapacitated() ) 
	{
		LiveSurvivorCounter survivors( LiveSurvivorCounter::SKIP_INCAPACITATED );
		ForEachPlayer( survivors );
		if ( survivors.GetCount() <= buddha.GetInt() )
		{
			int health = m_iHealth - info.GetDamage();
			if ( health < 2 )
			{
				m_iHealth = 10;
				info.SetDamage( 1 );
			}
		}
	}

	// Don't directly die from ledge hanging.  When we get to 1, we'll let go and fall to our death.
	if ( IsHangingFromLedge() && (info.GetDamageType() & DMG_POISON) )
	{
		if ( ( m_iHealth + GetHealthBuffer() - info.GetDamage() ) <= 0 )
		{
			// First, make any smoker let go
			if ( IsTongueVictim() )
			{
				GetTongueOwner()->AbilityDebug( this, "Tongue letting go on victim falling." );
				GetTongueOwner()->ReleaseTongueVictim();
			}

			// if we were moved back into the world (diagonal ledge etc) move us back to where we can fall.
			SetAbsOrigin( m_fallPos );
			SetAbsVelocity( Vector( 0, 0, -1 ) );

			m_iHealth = 1;
			SetHealthBuffer( 0.0f );

			m_isHangingFromLedge = false;
			ResetLightingOrigin();
			m_isIncapacitated = false;
			m_incapacitatedCause = NULL;
			m_incapacitatedTimer.Invalidate();
			m_isFallingFromLedge = true;
			m_canLetGoOfLedge = false;
			SetMoveType( MOVETYPE_WALK );
			IncapLog( "%s bled out and starts falling", this );

			CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
			EmitSound( "Player.Fall" );
			m_vocalizeTimer.Start( 5.0f );
			GetMusic()->OnFellToDeathFromLedgeHang();

			if ( m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer > 1 )
			{
				RecordDamageTaken( "world", m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer );
			}

			// we're falling to our death - search for cameras to look through
			CBaseEntity *camera = gEntList.FindEntityByClassnameNearestFast( pointDeathfallCameraStr, GetAbsOrigin(), 10000 );
			if ( camera && IsAbleToSee( camera, DISREGARD_FOV ) )
			{
				variant_t emptyVariant;
				camera->AcceptInput( "Enable", this, NULL, emptyVariant, 0 );
			}

			return 0;
		}
	}

	// Brock H. - TRS - 11/06/09
	// Tanks shouldn't take damage from physics objects
	// hit by a tank
	if ( IsA( ZOMBIE_TANK ) && (info.GetDamageType() & DMG_CRUSH) )
	{
		CPhysicsProp *pProp = NULL;

		pProp = dynamic_cast<CPhysicsProp*>(info.GetAttacker());

		if ( NULL == pProp )
		{
			pProp = dynamic_cast<CPhysicsProp*>(info.GetInflictor());
		}

		if ( NULL != pProp )
		{
			if ( pProp->IsPotentialTankProjectile() )
			{
				if ( pProp->WasHitByTank() )
				{
					return 0;
				}
			}
		}
	}

	// A tank has hit us with a car. Be thrown rather than incapped during the gauntlet.
	if( TheDirector->GetScriptedEventManager()->IsGauntletFinale() && (info.GetDamageType() & DMG_CRUSH) && info.GetInflictor() != NULL )
	{
		CTerrorPlayer *pAttackerPlayer = dynamic_cast<CTerrorPlayer*>( info.GetAttacker() );

		if( pAttackerPlayer != NULL && pAttackerPlayer->IsA( ZOMBIE_TANK ) )
		{
			Vector vecForce = info.GetInflictor()->GetAbsVelocity();
			vecForce.z = 0.0f;
			float flForce = VectorNormalize( vecForce );
			flForce = MIN( 300.0f, flForce * 1.5f );
			vecForce *= flForce;
			vecForce.z = 300.0f;

			// One quarter damage and throw the survivor.
			info.ScaleDamage( 0.25f );
			Fling( info.GetInflictor()->GetAbsVelocity(), PLAYERANIMEVENT_TANKPUNCHED, pAttackerPlayer, 3.0f );
		}
	}

	CTerrorWeapon *activeWeapon = assert_cast<CTerrorWeapon *> (GetActiveWeapon());
	if ( activeWeapon )
		activeWeapon->OnOwnerTakeDamage( info );

	return BaseClass::OnTakeDamage( info );
}

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::DrawDebugTextOverlays( void )
{
	int text_offset = BaseClass::DrawDebugTextOverlays();

	char tempstr[1024];
	Q_snprintf( tempstr, sizeof( tempstr ), "health: %d / %d", GetHealth(), GetMaxHealth() );
	EntityText( text_offset, tempstr, 0 );
	text_offset++;

	return text_offset;
}

//--------------------------------------------------------------------------------------------------------
ConVar survivor_friendly_fire_factor_easy( "survivor_friendly_fire_factor_easy", "0", FCVAR_CHEAT );
ConVar survivor_friendly_fire_factor_normal( "survivor_friendly_fire_factor_normal", "0.1", FCVAR_CHEAT );
ConVar survivor_friendly_fire_factor_hard( "survivor_friendly_fire_factor_hard", "0.3", FCVAR_CHEAT );
ConVar survivor_friendly_fire_factor_expert( "survivor_friendly_fire_factor_expert", "0.5", FCVAR_CHEAT );

ConVar SurvivorBurnFactorEasy( "survivor_burn_factor_easy", "0.2", FCVAR_CHEAT, "Flame damage multiplier" );
ConVar SurvivorBurnFactorNormal( "survivor_burn_factor_normal", "0.2", FCVAR_CHEAT, "Flame damage multiplier" );
ConVar SurvivorBurnFactorHard( "survivor_burn_factor_hard", "0.4", FCVAR_CHEAT, "Flame damage multiplier" );
ConVar SurvivorBurnFactorExpert( "survivor_burn_factor_expert", "1", FCVAR_CHEAT, "Flame damage multiplier" );

ConVar grenadelauncher_ff_scale( "grenadelauncher_ff_scale", "0.12", FCVAR_CHEAT, "ff scale for grenade launcher damage to other players" );
ConVar grenadelauncher_ff_scale_self( "grenadelauncher_ff_scale_self", "0.12", FCVAR_CHEAT, "ff scale for grenade launcher damage to other players" );

float CTerrorPlayer::GetFriendlyFireScale( const CTakeDamageInfo &info ) const
{
	float scale = 1.0f;

	CBaseEntity *attacker = info.GetAttacker();

	// fire damage is burn, but not bullet. burn and bullet together mean incendiary ammo.
	bool isFireDamage = (info.GetDamageType() & DMG_BURN) != 0 && (info.GetDamageType() & DMG_BULLET) == 0;
	if ( isFireDamage )
	{
		switch ( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
			scale *= SurvivorBurnFactorEasy.GetFloat();
			break;
		case DIFFICULTY_NORMAL:
			scale *= SurvivorBurnFactorNormal.GetFloat();
			break;
		case DIFFICULTY_HARD:
			scale *= SurvivorBurnFactorHard.GetFloat();
			break;
		case DIFFICULTY_IMPOSSIBLE:
			scale *= SurvivorBurnFactorExpert.GetFloat();
			break;
		}
	}
	else if ( attacker && IsOnASurvivorTeam() )
	{
		if( !IsASurvivorTeam( attacker->GetTeamNumber() ) )
		{
			return 1.0f;
		}

		// normally if you are damaging yourself then you don't get any reduction, but make an exception for explosive bullets.
		if ( attacker != this || info.GetDamageType() & DMG_EXPLODE_ON_IMPACT || info.GetDamageCustom() == TERROR_DMG_CUSTOM_GRENADELAUNCHER )
		{
			// for now, SurvivorBots just won't deal friendly fire damage at all
			if ( !attacker->IsNetClient() && !SurvivorBotFriendlyFire.GetBool() )
			{
				scale = 0.0f;
			}
			else
			{
				if ( FriendlyFireForgiveness.GetBool() && info.GetAttacker() == info.GetInflictor() )	// exclude fire and forget weapons like pipebombs and grenade launcher
				{
					// Filter out peripheral spray using a cylinder defined by the bounding box
					Vector vAttackerAim;
					((CBasePlayer *)attacker)->EyeVectors( &vAttackerAim );
					Vector vAttackerEye = attacker->EyePosition();
					Vector vCentroid = WorldSpaceCenter();
					Vector vClosestPoint;

					CalcClosestPointOnLine( vCentroid, vAttackerEye, vAttackerEye + vAttackerAim, vClosestPoint );

					float zMax = GetAbsOrigin().z + WorldAlignMaxs().z;
					float zMin = GetAbsOrigin().z + WorldAlignMins().z;

					if ( ( vClosestPoint.z > zMax || vClosestPoint.z < zMin ) || 
						 ( vCentroid.AsVector2D() - vClosestPoint.AsVector2D() ).LengthSqr() > Square( ( WorldAlignMaxs().x - WorldAlignMins().x ) * 0.5 ) )
					{
						return 0.0f;
					}
				}

				// Non-Expert FF gets reduced to CS levels, which is 35% for bullets, 100% for grenades.
				// Bullets that are explosive still get scaled like normal bullets.
				if ( GetDifficulty() != DIFFICULTY_IMPOSSIBLE && ( (info.GetDamageType() & DMG_BLAST) == 0 || (info.GetDamageType() & DMG_EXPLODE_ON_IMPACT) ) )
				{
					scale *= 0.35f;
				}

				// Ease off the curve for melee damage, since it starts pretty severely at 70 damage
				bool bIsMelee = ( info.GetDamageType() & DMG_MELEE ) > 0;

				if ( !bIsMelee )
				{
					// Easy and normal get a further reduction for all FF.
					// If FF is zero, all Pain reactions and effects still happen for training
					switch ( GetDifficulty() )
					{
					case DIFFICULTY_EASY:
						scale *= survivor_friendly_fire_factor_easy.GetFloat();
						break;
					case DIFFICULTY_NORMAL:
						scale *= survivor_friendly_fire_factor_normal.GetFloat();
						break;
					case DIFFICULTY_HARD:
						scale *= survivor_friendly_fire_factor_hard.GetFloat();
						break;
					case DIFFICULTY_IMPOSSIBLE:
						scale *= survivor_friendly_fire_factor_expert.GetFloat();
						break;
					}
				}
				else
				{
					switch ( GetDifficulty() )
					{
					case DIFFICULTY_EASY:
						scale *= survivor_friendly_fire_factor_easy.GetFloat();
						break;
					case DIFFICULTY_NORMAL:
					case DIFFICULTY_HARD:
					case DIFFICULTY_IMPOSSIBLE:
						scale *= survivor_friendly_fire_factor_normal.GetFloat();
						break;
					}
				}

				// further reduction for grenade launcher
				if ( info.GetDamageCustom() == TERROR_DMG_CUSTOM_GRENADELAUNCHER )
				{
					if ( info.GetAttacker() == this )
					{
						if( CTerrorGameRules::HasPlayerControlledZombies() )
						{
							// Players take heavier grenade damage from themselves in versus.
							// This does not affect damage done to others on the team, or the amount
							// of damage done to self in Campaign
							scale *= 0.65f;
						}
						else
						{
							scale *= grenadelauncher_ff_scale_self.GetFloat();
						}
					}
					else
					{
						scale *= grenadelauncher_ff_scale.GetFloat();
					}
				}

				// further reduction for the chainsaw
				if ( info.GetDamageType() & DMG_CHAINSAW )
				{
					scale *= 0.1f;
				}
			}
		}
	}

	return scale;
}

//--------------------------------------------------------------------------------------------------------
// delete the secondary weapon that is hanging around the world in the event that we die and are revived by defib
void CTerrorPlayer::RemoveSecondaryWeaponRestore( void )
{
	if ( m_hRestoreSecondaryWeapon.Get() != NULL )
	{
		UTIL_Remove( m_hRestoreSecondaryWeapon );
		m_hRestoreSecondaryWeapon = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetAdjustedDamage( const CTakeDamageInfo& info, float originalDamage, float adjustedDamage, bool headshot )
{
	CBaseCombatCharacter *pAttacker = ToBaseCombatCharacter( info.GetAttacker() );
	CTerrorPlayer *pAttackingPlayer = ToTerrorPlayer( pAttacker );
	CBaseEntity *pInflictor = info.GetInflictor();

	// Note! for bullet weapons, inflictor is the player, so this code will always fail.
	bool sniperAttack = false;
	CWeaponCSBase *activeWeapon = dynamic_cast< CWeaponCSBase * >(pInflictor);
	if ( pAttackingPlayer && activeWeapon && !pAttackingPlayer->GetUseEntity() )
	{
		sniperAttack = activeWeapon->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE || activeWeapon->GetWeaponType() == WEAPONTYPE_RIFLE;
	}

	// No damage multiplication for friendly fire
	if ( pAttackingPlayer && ( GetTeamNumber() == pAttackingPlayer->GetTeamNumber() ) )
	{
		adjustedDamage = originalDamage;
	}

	if ( IsA( ZOMBIE_TANK ) && pAttackingPlayer )
	{
		adjustedDamage = originalDamage;

		// versus mode
		// active weapon is a tier 2 shotgun
		// damage is DMG_BUCKSHOT, ie, not melee damage
		CWeaponCSBase *actualActiveWeapon = pAttackingPlayer->GetActiveCSWeapon();
		if ( actualActiveWeapon )
		{
			CCSWeaponInfo *pInfo = GetWeaponInfo( actualActiveWeapon->GetWeaponID() );
			if ( pInfo )
			{
				if ( pInfo->GetWeaponType() == WEAPONTYPE_SHOTGUN && pInfo->GetWeaponTier() == WEAPON_TIER_TWO && ( info.GetDamageType() & DMG_BUCKSHOT ) )
				{
					adjustedDamage *= z_tank_autoshotgun_dmg_scale.GetFloat();
				}
			}
		}
	}

	// Sniper headshots drop smokers and hunters (PvP only)
	if ( !MyNextBotPointer() && sniperAttack && headshot && ( IsA( ZOMBIE_HUNTER ) || IsA( ZOMBIE_SMOKER ) ) )
	{
		adjustedDamage = MAX( GetHealth(), adjustedDamage );
	}

	// Handle jockey special case
	if ( IsJockeyVictim() && info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
	{
		// Transfer all chest/head damage to the jockey
		if ( LastHitGroup() == HITGROUP_CHEST || LastHitGroup() == HITGROUP_HEAD || ( LastHitGroup() == HITGROUP_GENERIC && ( info.GetDamageType() & DMG_CHAINSAW ) ) )
		{
			GetJockeyAttacker()->TakeDamage( info );
		}

#ifdef _X360
		if ( LastHitGroup() == HITGROUP_STOMACH )
		{
			GetJockeyAttacker()->TakeDamage( info );
		}
#endif
		
		// Take no damage ourselves
		return 0.0f;
	}

	if ( IsA( ZOMBIE_JOCKEY ) && IsJockeyAttacker() )
	{
		if ( pAttackingPlayer && ( GetTeamNumber() == pAttackingPlayer->GetTeamNumber() ) && (info.GetDamageType() & (DMG_SLASH|DMG_CLUB)) )
		{
			// UNDONE: Infected damage to the jockey rider is just ignored. This is less intrusive than the
			// undesirable side-effects of transferring the damage to the survivor.
//			GetJockeyVictim()->TakeDamage( info );
			return 0.0f;
		}
	}

	// Handle charger special case
	if ( IsPummelVictim() )
	{
		// If it's not damage coming from the charger itself, and it's not burning damage, apply it to the charger.
		if ( ( info.GetAttacker() != GetPummelAttacker() ) && ( ( info.GetDamageType() & DMG_BURN ) == 0 ) )
		{
			GetPummelAttacker()->TakeDamage( info );
		}

		// Take no damage ourselves
		return 0.0f;
	}

	// Account for FF reductions
	CTakeDamageInfo adjustedInfo = info;
	adjustedInfo.SetDamage( adjustedDamage );
	adjustedDamage *= GetFriendlyFireScale( adjustedInfo );

	if ( info.GetDamageCustom() == TERROR_DMG_CUSTOM_GRENADELAUNCHER && IsA( ZOMBIE_TANK ) )
	{
		adjustedDamage *= z_tank_grenade_launcher_dmg_scale.GetFloat();
	}

	// Don't fall to 0 when code a second from now casts us to an int.
	if ( adjustedDamage > 0.0f )
		adjustedDamage = MAX( adjustedDamage, 1.0f );

	return adjustedDamage;
}


//--------------------------------------------------------------------------------------------------------
class NearbyCalmInhibitor
{
public:
	NearbyCalmInhibitor( const Vector &origin )
	{
		m_origin = origin;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( !player->IsOnASurvivorTeam() || !player->IsAlive() )
			return true;

		const float radius = 500.0f;
		Vector delta = m_origin - player->GetAbsOrigin();
		if ( delta.IsLengthGreaterThan( radius ) )
			return true;

		const float minTime = 1.0f;
		const float maxTime = SurvivorCalmWeaponDelay.GetFloat();

		float inhibitCalmTime = minTime + ( radius - delta.Length() ) / radius * ( maxTime - minTime );
		player->InhibitCalm( inhibitCalmTime );

		return true;
	}
private:
	Vector m_origin;
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnWeaponFired( void )
{
	// Mounted guns don't need to do the CCSPlayer's OnWeaponFired, because it's not lag-compensated
	if ( !GetUseEntity() )
	{
		BaseClass::OnWeaponFired();
	}

	// track when we last attacked
	m_previousFiredWeaponTime = m_lastFiredWeaponTimer.GetStartTime();
	m_lastFiredWeaponTimer.Start();

	NearbyCalmInhibitor calmInhibitor( GetAbsOrigin() );
	ForEachTerrorPlayer( calmInhibitor );

	GetMusic()->m_firedWeapon = true;

// re-enable this code if needed
#ifdef UNUSED_FOR_NOW
	// note when we last fired at an enemy (within 0.5 second resolution)
	if ( GetTeamNumber() == TEAM_SURVIVOR && GetTimeSinceLastFiredWeaponAtEnemy() > 0.5f )
	{
		const float aimTolerance = 0.05f;
		const float maxRange = 3000.0f;
		TargetScan< CBaseCombatCharacter > target( this, TEAM_ZOMBIE, aimTolerance, maxRange );
		ForEachActor( target );

		if ( target.GetTarget() != NULL )
		{
			// we were firing at someone
			m_lastFiredWeaponAtEnemyTimer.Start();
			//DevMsg( "%3.2f: FIRED AT ENEMY!\n", gpGlobals->curtime );
		}

		const CUtlVector< CBaseCombatCharacter * > &allTargets = target.GetAllTargets();
		for( int i = 0; i < allTargets.Count(); ++i )
		{
			CTerrorPlayer *currentTarget = dynamic_cast< CTerrorPlayer *>( allTargets[i] );
			if ( currentTarget )
			{
				currentTarget->OnFiredAt();
			}
		}
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::QueueScreenBloodSplatter( int numHits, float curDistance, SplatterType_t type )
{
	// Tell the shooter about this hit so he can splash blood on himself
	if ( curDistance < z_splatterdistance.GetFloat() )
	{
		if ( type == MELEE_SLASH_SPLATTER )
		{
			m_queuedMeleeSlashBloodSplatters += numHits;
		}
		else if ( type == MELEE_CLUB_SPLATTER )
		{
			m_queuedMeleeClubBloodSplatters += numHits;
		}
		else if ( type == MUD_SPLATTER )
		{
			m_queuedMudSplatters += numHits;
		}
		else
		{
			m_queuedBloodSplatters += numHits;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnMeleeAttack( void )
{
	m_lastMeleeTimer.Start();

	Assert( m_pCurrentCommand );
	if ( m_pCurrentCommand )
	{
		m_iLastWeaponFireUsercmd = m_pCurrentCommand->command_number;
	}
	GetMusic()->m_firedWeapon = true;

	// Potentially say something if we to a bash with a healing item
	CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
	if ( pWeapon )
	{
		CSWeaponType type = pWeapon->GetWeaponType();
		if ( type == WEAPONTYPE_HEALING || type == WEAPONTYPE_REVIVING )
		{
			CFmtStr modifiers( "Item:%s", pWeapon->GetResponseRulesWeaponName() );
			SpeakIfAllowed( "BashWithItem",SPEECH_PRIORITY_NORMAL, modifiers );
		}
	}

	StopDragging();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFiredAt( void )
{
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WantsLagCompensationOnEntity( const CBaseEntity *entity, const CUserCmd *pCmd, const CBitVec<MAX_EDICTS> *pEntityTransmitBits ) const
{
	return Named::CTerrorPlayer_WantsLagCompensationOnEntity.Invoke( [&]() -> bool
	{
	// No need to lag compensate at all if we're not attacking in this command and
	// we haven't attacked recently.

	// need to look at IN_ATTACK2 also
	bool attacking = ( pCmd->buttons & IN_ATTACK ) != 0;
	bool altAttacking = ( pCmd->buttons & IN_ATTACK2 ) != 0;
	bool wasAttacking = pCmd->command_number - m_iLastWeaponFireUsercmd <= 5;

	if ( !attacking && !altAttacking && !wasAttacking )
		return false;

	const CTerrorPlayer *pEntityPlayer = ToTerrorPlayer( entity );
	if ( pEntityPlayer && ( pEntityPlayer->IsJockeyAttacker() || pEntityPlayer->IsCarryVictim() ) )
	 	return false;

	return CBasePlayer::WantsLagCompensationOnEntity( entity, pCmd, pEntityTransmitBits );
	}, this, entity, pCmd, pEntityTransmitBits );
}	


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Deafen( float flDistance, float delay, float intensityScale )
{
	// Spectators don't get deafened
	if ( (GetObserverMode() == OBS_MODE_NONE)  ||  (GetObserverMode() == OBS_MODE_IN_EYE) )
	{
		// dsp presets are defined in hl2/scripts/dsp_presets.txt

		int effect;

		if ( flDistance < intensityScale * ZombieDeafenRadiusOne.GetFloat() )
		{
			effect = 134;
		}
		else if ( flDistance < intensityScale * ZombieDeafenRadiusTwo.GetFloat() )
		{
			effect = 135;
		}
		else if ( flDistance < intensityScale * ZombieDeafenRadiusThree.GetFloat() )
		{
			effect = 136;
		}
		else 
		{
			// too far for us to get an effect
			return;
		}

		// start effect in the future
		m_deafenAmount = effect;
		m_deafenTimer.Start( delay );

		//TODO: bots can't hear sound for a while?
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::SetObserverTarget( CBaseEntity *target )
{
	// do NOT chain through to the base class - it assumes things about roaming that we dont want

	// allow clearing the observer target
	if ( target )
	{
		if ( !IsValidObserverTarget( target ) )
			return false;
	}

	if ( target == m_hObserverTarget.Get() )
	{
		// reset fov to default
		SetFOV( this, 0 );	

		// Stop any pending deafenings
		m_deafenAmount = 0;
		m_deafenTimer.Invalidate();
		return true;
	}

	// set new target
	m_hObserverTarget.Set( target ); 

	// reset fov to default
	SetFOV( this, 0 );	

	// Stop any pending deafenings
	m_deafenAmount = 0;
	m_deafenTimer.Invalidate();

	if ( target && m_iObserverMode == OBS_MODE_ROAMING && !IsFakeClient() )
	{
		const char *cinematic = engine->GetClientConVarValue( entindex(), "spec_cinematic" );
		if ( !cinematic || atoi( cinematic ) == 0 )
		{
			Vector	dir, end;
			Vector	start = target->EyePosition();

			AngleVectors( target->EyeAngles(), &dir );
			VectorNormalize( dir );
			VectorMA( start, -64.0f, dir, end );

			const int Size = 8;
			Vector mins( -Size, -Size, -Size );
			Vector maxs( Size, Size, Size );
			Ray_t ray;
			ray.Init( start, end, mins, maxs );

			trace_t	tr;
			MDLCACHE_CRITICAL_SECTION();
			UTIL_TraceRay( ray, PlayerSolidMask(), target, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );

			JumptoPosition( tr.endpos - VEC_DEAD_VIEWHEIGHT, target->EyeAngles() );
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
// Purpose: Generate a specific game event to indicate that a boomer is very near this player.
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::BoomerVisibilityMonitorCallback( CBaseEntity *pBoomer, CBasePlayer *pViewingPlayer )
{
	CTerrorPlayer *pBoomerPlayer = ToTerrorPlayer( pBoomer );

	if ( pBoomerPlayer && pBoomerPlayer->GetClass() == ZOMBIE_BOOMER )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "boomer_near" );
		if ( event )
		{
			event->SetInt( "userid", pBoomerPlayer->GetUserID() );
			event->SetInt( "victim", pViewingPlayer->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	return false; // don't generate the generic event.
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResetMaxSpeed( void )
{
	SetMaxSpeed( GetRunTopSpeed() );
}

//-------------------------------------------------------------------------------------------------
/**
 * Check if we want to take action on the chat text before it is sent.  We can modify *p to
 * change what is said, or set *p to 0 to prevent anything from being said.
 */
void CTerrorPlayer::CheckChatText( char *p, int bufsize )
{
	if ( !p || !bufsize )
		return;

	if ( *p != '/' )
		return;

	if ( Q_strnicmp( p, "/report", 7 ) == 0 )
	{
		// zero out the chat string, and step past the '/'
		*p++ = '\0';

		// exec the remainder as a concommand
		engine->ClientCommand( edict(), "%s", p );
	}
}


//--------------------------------------------------------------------------------------------------------
class FindBotSpectator
{
public:
	SurvivorBot *m_survivorBot;
	BossZombiePlayerBot *m_zombieBot;
	const CTerrorPlayer *m_human;

	FindBotSpectator( const CTerrorPlayer *human )
	{
		m_survivorBot = NULL;
		m_zombieBot = NULL;
		m_human = human;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			SurvivorBot *bot = dynamic_cast< SurvivorBot * >( player );
			if ( bot )
			{
				if ( bot->GetHumanSpectatorUserID() == m_human->GetUserID() )
				{
					m_survivorBot = bot;
					return false;	// early out
				}
			}
		}
		else if ( player->GetTeamNumber() == TEAM_ZOMBIE )
		{
			BossZombiePlayerBot *bot = dynamic_cast< BossZombiePlayerBot * >( player );
			if ( bot )
			{
				if ( bot->GetHumanSpectatorUserID() == m_human->GetUserID() )
				{
					m_zombieBot = bot;
					return false;	// early out
				}
			}
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WantsRoamingObserverMode( void ) const
{
	const char *spec_allowroaming = engine->GetClientConVarValue( entindex(), "spec_allowroaming" );
	if ( spec_allowroaming && !atoi( spec_allowroaming ) )
	{
		return false;
	}

	if ( GetTeamNumber() == TEAM_SPECTATOR )
	{
		FindBotSpectator findBot( this );
		ForEachTerrorPlayer( findBot );
		if ( findBot.m_survivorBot || findBot.m_zombieBot )
		{
			return false;
		}
	}

	return true;
}


extern CBaseEntity *GetNextCommandEntity( CBasePlayer *pPlayer, const char *name, CBaseEntity *ent );
// Handler for sb_takecontrol command
CON_COMMAND_F( sb_takecontrol, "Take control of a bot.", FCVAR_CHEAT )
{
	CTerrorPlayer *pPlayer = static_cast<CTerrorPlayer*>( UTIL_GetCommandClient() );

	if ( !pPlayer )
		return;

	CTerrorPlayer *pTargetPlayer = NULL;

	const char *pchName = args[ 1 ];

	if ( pchName[ 0 ] )
	{
		// If we don't explicitly want to cycle find the character by name
 		if ( Q_stricmp( pchName, "next" ) != 0 )
		{
			SurvivorCharacterType iCharacter = GetCharacterFromName( pchName );
			pTargetPlayer = CTerrorPlayer::GetPlayerByCharacter( iCharacter );

			// Not a valid character
			if ( !pTargetPlayer || !pTargetPlayer->IsBot() )
				return;
		}
	}
	else
	{
		CBaseEntity *pTarget = GetNextCommandEntity( pPlayer, "", NULL );
		pTargetPlayer = ToTerrorPlayer( pTarget );
	}

	if ( !pTargetPlayer || !pTargetPlayer->IsBot() || pTargetPlayer->GetTeamNumber() != TEAM_SURVIVOR )
	{
		// No valid bot under our crosshair, so let's cycle
		pTargetPlayer = NULL;

		int iCurrentCharacter = pPlayer->GetCharacter();

		// Cycle to find the next valid bot
		int iNextCharacter = ( iCurrentCharacter + 1 ) % NUM_SURVIVOR_CHARACTERS;

		while ( iNextCharacter != iCurrentCharacter && !pTargetPlayer )
		{
			CTerrorPlayer *pCharacter = CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType( iNextCharacter ) );

			if ( pCharacter && pCharacter->IsBot() )
			{
				// Found a valid one!
				pTargetPlayer = pCharacter;
			}

			iNextCharacter = ( iNextCharacter + 1 ) % NUM_SURVIVOR_CHARACTERS;
		}

		// Couldn't find a valid bot to control
		if ( !pTargetPlayer )
			return;
	}

	// Make sure no bot thinks we're going to take over from them
	FindBotSpectator findBot( pPlayer );
	ForEachTerrorPlayer( findBot );
	if ( findBot.m_survivorBot )
	{
		findBot.m_survivorBot->ResetHumanSpectator();
	}
	if ( findBot.m_zombieBot )
	{
		findBot.m_zombieBot->ResetHumanSpectator();
	}

	// Set player to spectate bot to hook into TakeOverBot code
	SurvivorBot *pSurvivorBot = static_cast<SurvivorBot*>( pTargetPlayer );
	pPlayer->ChangeTeam( TEAM_SPECTATOR );
	pSurvivorBot->SetHumanSpectator( pPlayer );
	pPlayer->SetObserverTarget( pSurvivorBot );

	// Force the take over
	pPlayer->TakeOverBot();
}

//--------------------------------------------------------------------------------------------------------
// Returns true if the player can take over a survivor bot's spot
bool CTerrorPlayer::TakeOverBot( bool force )
{
	return Named::CTerrorPlayer_TakeOverBot.Invoke( [&]() -> bool
	{
	FindBotSpectator findBot( this );
	ForEachTerrorPlayer( findBot );

	if ( force || GetTeamNumber() == TEAM_SPECTATOR )
	{
		if ( findBot.m_survivorBot )
		{
			DevMsg( 1, "[TAKEOVER]: %s (%d) is trying to take over %s\n", GetPlayerName(), GetUserID(), SurvivorCharacterName( findBot.m_survivorBot->GetCharacter() ) );
		}

		// Don't bother taking over a bot during transitions...
		// Unless we're restoring a player or waiting to leave the checkpoint
		if ( findBot.m_survivorBot && (TheDirector->GetSessionManager()->AllowBotTakeover() || m_isDoingRestoreNow) )
		{
			float idleTime = gpGlobals->curtime - m_flLastMovement;

			DevMsg( 1, "[TAKEOVER]: %s (%d) possessed %s\n", GetPlayerName(), GetUserID(), SurvivorCharacterName( findBot.m_survivorBot->GetCharacter() ) );

			findBot.m_survivorBot->SetHumanSpectator( NULL );
			SurvivorReplacement replacement;
			replacement.Save( findBot.m_survivorBot );

			// Force the bot to spectator, freeing up the slot for ourselves
			findBot.m_survivorBot->ChangeTeam( TEAM_SPECTATOR );

			replacement.Restore( findBot.m_survivorBot, this );

			m_bIdleWhenTakingOverBot = idleTime >= DirectorAFKTimeout.GetFloat();

			IGameEvent *event = gameeventmanager->CreateEvent( "bot_player_replace" );
			if ( event )
			{
				event->SetInt( "player", GetUserID() );
				event->SetInt( "bot", findBot.m_survivorBot->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			return true;
		}
	}

	if ( force || GetTeamNumber() == TEAM_SPECTATOR || GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( findBot.m_zombieBot )
		{
			findBot.m_zombieBot->SetHumanSpectator( NULL );
			ZombieReplacement replacement;
			replacement.Save( findBot.m_zombieBot );

			// Force the bot to spectator, freeing up the slot for ourselves
			findBot.m_zombieBot->ChangeTeam( TEAM_SPECTATOR );

			replacement.Restore( findBot.m_zombieBot, this );

			IGameEvent *event = gameeventmanager->CreateEvent( "bot_player_replace" );
			if ( event )
			{
				event->SetInt( "player", GetUserID() );
				event->SetInt( "bot", findBot.m_zombieBot->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			return true;
		}
	}

	return false;
	}, this, force );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Take over control of a specific zombie that was previously controlled by a Bot
 */
void CTerrorPlayer::TakeOverZombieBot( CTerrorPlayer *zombieBot )
{
	bool wasDucking = zombieBot->IsDucking() || ( zombieBot->GetFlags() & FL_DUCKING );

	// un-Moveparent us from anything we might have been parented to before (for the jockey specifically)
	SetParent( NULL );

	ZombieReplacement replacement;
	replacement.Save( zombieBot );

	// Force the bot to spectator, freeing up the slot for ourselves
	zombieBot->ChangeTeam( TEAM_SPECTATOR );

	replacement.Restore( zombieBot, this );

	IGameEvent *event = gameeventmanager->CreateEvent( "bot_player_replace" );
	if ( event )
	{
		event->SetInt( "player", GetUserID() );
		event->SetInt( "bot", zombieBot->GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	// make sure we are ducking when we take over if the bot was ducking, that way we won't be stuck
	if ( wasDucking )
	{
		m_nButtons |= IN_DUCK;
		AddFlag( FL_DUCKING );
		m_Local.m_bDucked = true;
		m_Local.m_bDucking = true;
		m_Local.m_nDuckTimeMsecs = 0;
		SetViewOffset( VEC_DUCK_VIEW );
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}
}

// The named SDKCall surface includes every infected factory, independent of which replacements are enabled.
template Smoker *NextBotCreatePlayerBot<Smoker>( const char * );
template Boomer *NextBotCreatePlayerBot<Boomer>( const char * );
template Hunter *NextBotCreatePlayerBot<Hunter>( const char * );
template Spitter *NextBotCreatePlayerBot<Spitter>( const char * );
template Jockey *NextBotCreatePlayerBot<Jockey>( const char * );
template Charger *NextBotCreatePlayerBot<Charger>( const char * );
template Tank *NextBotCreatePlayerBot<Tank>( const char * );

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::ReplaceWithBot( bool allowReplacingBots )
{
	if ( IsBot() && !allowReplacingBots )
		return NULL;

	if ( ( !IsAlive() || IsGhost() ) && GetTeamNumber() == TEAM_ZOMBIE )
		return NULL;

	if ( nav_edit.GetBool() || TheDirector->IsUpdatingTeams() )
		return NULL;

	MEM_ALLOC_CREDIT();
	CTerrorPlayer *bot = NULL;

	if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		if ( TheDirector->NoSurvivorBots() )
		{
			return NULL;
		}

		SurvivorReplacement replacement;
		SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;
		replacement.Save( this );
		character = GetCharacter();

		m_survivorCharacter = INVALID_SURVIVOR_CHARACTER;
		SetModel( InfectedModels[ ZOMBIE_HUNTER ][0] );

		bot = NextBotCreatePlayerBot< SurvivorBot >( SurvivorCharacterDisplayName( character ) );
		if ( bot )
		{
			if ( allowReplacingBots )
			{
				Assert( IsBot() );
				ChangeTeam( TEAM_SPECTATOR );	// the bot is still on the survivors, so switch him to spectator so we have an open slot to replace him with
			}

			replacement.Restore( this, bot );
		}

		m_survivorCharacter = character;
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		ZombieReplacement replacement;
		replacement.Save( this );

		switch ( GetClass() )
		{
		case ZOMBIE_HUNTER:
			bot = NextBotCreatePlayerBot< Hunter >( "Hunter" );
			break;
		case ZOMBIE_JOCKEY:
			bot = NextBotCreatePlayerBot< Jockey >( "Jockey" );
			break;
		case ZOMBIE_SPITTER:
			bot = NextBotCreatePlayerBot< Spitter >( "Spitter" );
			break;
		case ZOMBIE_CHARGER:
			bot = NextBotCreatePlayerBot< Charger >( "Charger" );
			break;
		case ZOMBIE_SMOKER:
			bot = NextBotCreatePlayerBot< Smoker >( "Smoker" );
			break;
		case ZOMBIE_BOOMER:
			bot = NextBotCreatePlayerBot< Boomer >( "Boomer" );
			break;
		case ZOMBIE_TANK:
			bot = NextBotCreatePlayerBot< Tank >( "Tank" );
			break;
		}
		if ( bot )
		{
			replacement.Restore( this, bot );
		}
	}

	if ( bot )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_bot_replace" );
		if ( event )
		{
			event->SetInt( "player", GetUserID() );
			event->SetInt( "bot", bot->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
		return bot;
	}
	else
	{
		return NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
typedef const char * SortStringType;
static int CaseInsensitiveStringSort(const SortStringType *s1, const SortStringType *s2)
{
	return stricmp( *s1, *s2 );
}

//--------------------------------------------------------------------------------------------------------
class FindUnusedSurvivorCharacter
{
public:
	SurvivorBot *m_survivorBot;

	FindUnusedSurvivorCharacter( const CTerrorPlayer *human )
	{
		m_survivorBot = NULL;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			SurvivorBot *bot = dynamic_cast< SurvivorBot * >( player );
			if ( bot )
			{
				if ( bot->HasAHumanSpectator() == false && bot->IsAlive() )
				{
					m_survivorBot = bot;
					return false;	// early out
				}
			}
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::ClientCommand( const CCommand &args )
{
	const char *pcmd = args[0];

	if ( FStrEq( pcmd, "activitylist" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		CUtlVector< const char * > activityNames;
		MDLCACHE_CRITICAL_SECTION();
		CStudioHdr *hdr = GetModelPtr();
		for ( int i=0; i<hdr->GetNumSeq(); ++i )
		{
			const char *activityName = GetSequenceActivityName( i );
			if ( activityName && *activityName && !activityNames.HasElement( activityName ) )
			{
				activityNames.AddToTail( activityName );
			}
		}

		activityNames.Sort( CaseInsensitiveStringSort );

		Msg( "=====================================\n" );
		Msg( "%s\n", STRING( GetModelName() ) );
		for ( int i=0; i<activityNames.Count(); ++i )
		{
			Msg( "%s\n", activityNames[i] );
		}
		return true;
	}

	if ( sv_cheats->GetBool() )
	{
		if ( FStrEq( pcmd, "francis" ) )
		{
			TheDirector->AddSurvivorBot( SURVIVOR_BIKER );
			return true;
		}

		if ( FStrEq( pcmd, "louis" ) )
		{
			TheDirector->AddSurvivorBot( SURVIVOR_MANAGER );
			return true;
		}

		if ( FStrEq( pcmd, "zoey" ) )
		{
			TheDirector->AddSurvivorBot( SURVIVOR_TEENGIRL );
			return true;
		}
	}	

	if ( FStrEq( pcmd, "spectate" ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return true;
		}
	}

	if ( FStrEq( pcmd, "unstick" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		WarpToValidPositionIfStuck();
		return true;
	}

	if ( FStrEq( pcmd, "red" ) )
	{
		color32_s color = { 255, 0, 0, ZombieDamageScreenFadeAlpha.GetFloat() };
		const float fadeTime = ZombieDamageScreenFadeDuration.GetFloat();
		UTIL_ScreenFade( this, color, fadeTime, 0.0f, FFADE_IN );
		return true;
	}

	if ( FStrEq( pcmd, "dsp" ) )
	{
		if ( args.ArgC() == 2 )
		{
			CSingleUserRecipientFilter user( this );
			enginesound->SetPlayerDSP( user, atoi( args[1] ), false );
		}
		return true;
	}

	// Bots mimic our client commands.
	if ( abs(bot_mimic.GetInt()) == entindex() && !IsBot() && sv_cheats->GetBool() && V_stristr( pcmd, "spec" ) == NULL )
	{
		for ( int i=1; i <= gpGlobals->maxClients; i++ )
		{
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( pPlayer && pPlayer->IsBot() )
			{
				pPlayer->ClientCommand( args );
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "invnext" ) || FStrEq( pcmd, "invprev" ) )
	{
		if ( IsBot() )
		{
			CWeaponCSBase *currentWeapon = GetActiveCSWeapon();
			CWeaponCSBase *bestWeapon = NULL;
			CSWeaponID bestID = WEAPON_NONE;

			bool forward = FStrEq( pcmd, "invnext" );

			// search all the weapons looking for the closest next
			for ( int i = 0; i < MAX_WEAPONS; i++ )
			{
				CWeaponCSBase *weapon = GetCSWeapon( (CSWeaponID)i );
				if ( !weapon )
					continue;

				if ( weapon == currentWeapon || !weapon->CanBeSelected() )
					continue;

				CSWeaponID weaponID = weapon->GetWeaponID();
				CSWeaponID currentWeaponID = currentWeapon->GetWeaponID();
				if ( forward )
				{
					if ( bestID == WEAPON_NONE && weaponID < currentWeaponID )
					{
						bestWeapon = weapon;
						bestID = weaponID;
					}
				}
				else
				{
					if ( bestID == WEAPON_NONE && weaponID > currentWeaponID )
					{
						bestWeapon = weapon;
						bestID = weaponID;
					}
				}
			}

			if ( bestWeapon )
			{
				Weapon_Switch( bestWeapon );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "survival_record" ) )
	{
		// Cheat protection to make sure client didn't type a command into the console
		uint64 uiTime;
		unsigned int nCookie;
		
		if ( 1 != sscanf( args[1], "%llu", &uiTime ) )
			return false;
		if ( 1 != sscanf( args[2], "%u", &nCookie ) )
			return false;

		unsigned int nRandom = ( uiTime >> ( 7 * 8 ) ) & 0xFF;
		uiTime &= ~( 0xFFull << ( 7*8 ) );
		nCookie ^= nRandom;

		player_info_t pi;
		if ( !engine->GetPlayerInfo( entindex(), &pi ) )
			return false;

		char cookie[256];
		Q_snprintf( cookie, sizeof( cookie ), "%s*%llu", STRING( gpGlobals->mapname ), pi.xuid );
		Q_strlower( cookie );

		unsigned int nCookieExpected = ( unsigned int ) CRC32_ProcessSingleBuffer( cookie, Q_strlen( cookie ) );
		if ( nCookie != nCookieExpected )
			return false;

		// Convert nTime from hundredths of a second to seconds
		UpdateSurvivalRecordTime( uint32( uiTime ) * 0.01f ); 
	}

	if ( FStrEq( pcmd, "jointeam" ) ) 
	{
#ifdef _DEMO
		return false;
#endif
		if ( args.ArgC() < 2 )
		{
			Warning( "Player sent bad jointeam syntax\n" );
		}

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			m_flLastMovement = gpGlobals->curtime;

			static ConVarRef sv_cheats( "sv_cheats" );
			if ( GetTeamSwitchRule() != SWITCH_ALLOWED && !sv_cheats.GetBool() )
				return true;

			const char *teamName = args[1];
			int iTeam = atoi( teamName );
			if ( iTeam == 0 )
			{
				if ( FStrEq( teamName, "Survivor" ) )
				{
					iTeam = TEAM_SURVIVOR;
				}
				else if ( FStrEq( teamName, "Infected" ) )
				{
					iTeam = TEAM_ZOMBIE;
				}			
				else if ( FStrEq( teamName, "Spectator" ) )
				{
					iTeam = TEAM_SPECTATOR;
				}			
			}

			if ( !developer.GetInt() && !sv_cheats.GetBool() )
			{
				if ( iTeam != TEAM_SURVIVOR && iTeam != TEAM_ZOMBIE )
				{
					return true;
				}
			}

			if ( iTeam == GetTeamNumber() )
				return true;

			int oldTeamNumber = GetTeamNumber();
			const char *characterName = NULL;
			SurvivorCharacterType selectedCharacter = INVALID_SURVIVOR_CHARACTER;

			if ( iTeam == TEAM_SURVIVOR )
			{
				CTerrorPlayer *player = NULL;
				
				if ( args.ArgC() > 2 )
				{
					characterName = args[2];
					selectedCharacter = GetCharacterFromName( characterName );

					if ( selectedCharacter == INVALID_SURVIVOR_CHARACTER )
					{
						// invalid character ?
						ShowViewPortPanel( PANEL_TEAM, true );
						return true;
					}

					player = GetPlayerByCharacter( selectedCharacter );
					if ( player && !player->IsBot() )
					{
						player = NULL;
					}
				}
				else
				{
					// Get the character name of an available bot
					// if no bots are available, show the team menu again

					FindUnusedSurvivorCharacter findBot( this );
					ForEachTerrorPlayer( findBot );
	
					if ( findBot.m_survivorBot )
					{
						player = findBot.m_survivorBot;
					}
					else	
					{
						// no available slots
						ShowViewPortPanel( PANEL_TEAM, true );
						return true;
					}
				}

				SurvivorBot *bot = dynamic_cast< SurvivorBot * >( player );
				if ( bot )
				{
					// Make sure no bot thinks we're going to take over from them
					FindBotSpectator findBot( this );
					ForEachTerrorPlayer( findBot );
					if ( findBot.m_survivorBot )
					{
						findBot.m_survivorBot->ResetHumanSpectator();
					}
					if ( findBot.m_zombieBot )
					{
						findBot.m_zombieBot->ResetHumanSpectator();
					}

					// spectate the bot with the intent to take over
					ChangeTeam( TEAM_SPECTATOR );
					bot->SetHumanSpectator( this );
					SetObserverTarget( bot );
					if ( GetObserverMode() == OBS_MODE_ROAMING )
					{
						SetObserverMode( OBS_MODE_CHASE );
					}

					ShowViewPortPanel( PANEL_SPECGUI, false );

					// In Versus, we immediately take over bots
					if ( !bot->IsAlive() || CTerrorGameRules::HasPlayerControlledZombies() )
					{
						// Force the take over
						TakeOverBot();
					}
					else
					{
						KeyValues *data = new KeyValues("data");
						SurvivorCharacterType character = bot->GetCharacter();
						data->SetInt( "character", character );
						ShowViewPortPanel( PANEL_TAKEOVER_SURVIVOR_BAR, true, data );
						data->deleteThis();
					}

					if ( GetTeamNumber() != oldTeamNumber )
					{
						++m_cTeamSwitches;
					}
					return true;
				}				
			}

			HandleCommand_JoinTeam( iTeam, selectedCharacter );

			if ( GetTeamNumber() != oldTeamNumber )
			{
				// we changed team via a menu - tell it to close
				ShowViewPortPanel( PANEL_TEAM, false );
				++m_cTeamSwitches;
			}
			else if ( GetTeamNumber() != iTeam )
			{
				ShowViewPortPanel( PANEL_TEAM, true );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "spec_next" ) ) // spectator +attack
	{
		if ( TakeOverBot() )
		{
			ShowViewPortPanel( PANEL_TAKEOVER_SURVIVOR_BAR, false );
			return true;
		}

		// fall through to CBasePlayer::ClientCommand's spec_next
	}

	if ( FStrEq( pcmd, "dance" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( IsA( ZOMBIE_TANK ) && IsAlive() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 2 );
		}

		return true;
	}

	if ( FStrEq( pcmd, "stagger_forward" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( IsAlive() && GetTeamNumber() == TEAM_ZOMBIE )
		{
			Vector forward;
			EyeVectors( &forward );
			forward *= 300.0f;
			OnShovedBySurvivor( NULL, forward );
		}
		else if ( IsAlive() && GetTeamNumber() == TEAM_SURVIVOR )
		{
			Vector forward;
			EyeVectors( &forward );
			forward *= 300.0f;
			OnStaggered( this );
		}
		return true;
	}

	if ( FStrEq( pcmd, "give_tank" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		RemoveAllItems( true );
		GiveNamedItem( "weapon_tank_claw" );

		if ( m_customAbility.Get() )
			UTIL_Remove( m_customAbility.Get() );
		m_customAbility.GetForModify() = (CBaseAbility *)CBaseEntity::Create( "ability_throw", EyePosition(), GetAbsAngles(), this );
		if ( m_customAbility.Get() )
			m_customAbility.Get()->OnCreate( this );

		return true;
	}

	if ( FStrEq( pcmd, "give_survivor" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		RemoveAllItems( true );
		GiveNamedItem( "weapon_pistol" );

		if ( m_customAbility.Get() )
			UTIL_Remove( m_customAbility.Get() );

		return true;
	}

	if ( FStrEq( pcmd, "smoke" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		// emit toxic gas cloud
		CDisablePredictionFiltering sendToAll;
		DispatchParticleEffect( "smoker_smokecloud", GetAbsOrigin(), GetAbsAngles(), this );
		DispatchParticleEffect( "smoker_smokecloud_camera", GetAbsOrigin(), GetAbsOrigin() + Vector (0, 0, 24 ), vec3_angle, NULL );

		return true;
	}

	if ( FStrEq( pcmd, "fullpull" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		for ( int i=1; i<=gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *smoker = ToTerrorPlayer( UTIL_PlayerByIndex(i) );
			if ( smoker && smoker->GetTeamNumber() == TEAM_ZOMBIE && smoker->IsA( ZOMBIE_SMOKER ) && smoker->IsAlive() && smoker != this )
			{
				OnStaggered( smoker );
				return true;
			}
		}

		OnStaggered( this );
		return true;
	}

	if ( FStrEq( pcmd, "damage_me" ) )
	{
		// Do a quarter of my max health in damage
		if ( !IsAlive() || !sv_cheats->GetBool() )
			return true;

		CTakeDamageInfo info( this, this, GetMaxHealth() / 4, DMG_NEVERGIB );
		TakeDamage( info );

		return true;
	}

	if ( FStrEq( pcmd, "limp" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		if ( IsIncapacitated() )
		{
			OnRevived();
		}

		if ( args.ArgC() == 2 )
		{
			SetHealthBuffer( atof( args[1] ) );
		}
		else
		{
			SetHealthBuffer( 50.0f );
		}
		CTakeDamageInfo info( this, this, GetHealth(), DMG_NEVERGIB );
		TakeDamage( info );

		return true;
	}

	if ( FStrEq( pcmd, "fumes" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		if ( IsIncapacitated() )
		{
			OnRevived();
		}

		SetHealthBuffer( 1.0f );
		CTakeDamageInfo info( this, this, GetHealth(), DMG_NEVERGIB );
		TakeDamage( info );

		return true;
	}

	if ( FStrEq( pcmd, "incap" ) )
	{
		if ( !IsAlive() || !sv_cheats->GetBool() )
			return true;

		if ( GetMoveType() == MOVETYPE_NOCLIP )
		{
			RemoveEFlags( EFL_NOCLIP_ACTIVE );
			SetMoveType( MOVETYPE_WALK );
		}

		SetHealthBuffer( 0.0f );
		CTakeDamageInfo info( this, this, GetHealth(), DMG_NEVERGIB );
		TakeDamage( info );

		return true;
	}

	if ( FStrEq( pcmd, "revive" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( IsAlive() && GetTeamNumber() == TEAM_SURVIVOR && IsIncapacitated() )
		{
			if ( IsBeingRevived() || IsBeingDragged() )
			{
				return true;
			}

			StartReviving( this );
		}
		else
		{
			CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
			for ( int i=0; i<survivors->GetNumPlayers(); ++i )
			{
				CTerrorPlayer *survivor = ToTerrorPlayer( survivors->GetPlayer( i ) );
				if ( survivor->IsAlive() && survivor->GetTeamNumber() == TEAM_SURVIVOR && survivor->IsIncapacitated() )
				{
					if ( survivor->IsBeingRevived() || survivor->IsBeingDragged() )
					{
						continue;
					}

					survivor->StartReviving( survivor );
				}
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "it" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		OnVomitedUpon( NULL, false );

		return true;
	}

	if ( FStrEq( pcmd, "it_fp" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		m_vomitStart = gpGlobals->curtime;
		return true;
	}

	if ( FStrEq( pcmd, "saliva" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		m_salivaStart = gpGlobals->curtime;
		return true;
	}

	if ( FStrEq( pcmd, "bashed" ) )
	{
		if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR || !sv_cheats->GetBool() )
			return true;

		m_bashedStart = gpGlobals->curtime;
		return true;
	}

	if ( FStrEq( pcmd, "rescue" ) )
	{
		if ( !IsAlive() && sv_cheats->GetBool() )
		{
			if ( GetTeamNumber() == TEAM_SURVIVOR )
			{
				HighestFlowDistance highestFlow;
				ForEachTerrorPlayer( highestFlow );

				CSurvivorRescue *bestRescue = NULL;
				float bestFlow = 0.0f;

				if ( highestFlow.m_flow > 0 )
				{
					CSurvivorRescue *rescue = NULL;
					while ( (rescue = (CSurvivorRescue *)gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr  )) != NULL )
					{
						if ( rescue->IsCallingForHelp() )
							continue;

						if ( rescue->GetFlowDistance() > highestFlow.m_flow + 50.0f )
							continue;

						if ( rescue->GetFlowDistance() < bestFlow )
							continue;

						bestFlow = rescue->GetFlowDistance();
						bestRescue = rescue;
					}
				}

				if ( bestRescue )
				{
					bestRescue->CallForHelp( this );
					inputdata_t input;
					input.pActivator = this;
					bestRescue->InputRescue( input );
				}
				else
				{
					CSurvivorRescue *rescue = NULL;
					while ( (rescue = (CSurvivorRescue *)gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr )) != NULL )
					{
						if ( rescue->IsCallingForHelp() )
							continue;

						rescue->CallForHelp( this );
						inputdata_t input;
						input.pActivator = this;
						rescue->InputRescue( input );
						break;
					}
				}
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "respawn" ) )
	{
		if ( sv_cheats->GetBool() )
		{
			if ( !IsAlive() )
			{
				if ( GetTeamNumber() == TEAM_SURVIVOR )
				{
					State_Transition( STATE_ACTIVE );
					Spawn();
					TakeHealth( GetMaxHealth(), DMG_GENERIC );
				}
			}
		}

		return true;
	}
	
	if ( FStrEq( pcmd, "suppress" ) )
	{
		if ( sv_cheats->GetBool() )
		{
			if ( GetActiveTerrorWeapon() )
			{
				GetActiveTerrorWeapon()->SuppressHelpingHands();
			}
		}
		
		return true;
	}

	if ( FStrEq( pcmd, "respawn_all" ) )
	{
		if ( sv_cheats->GetBool() )
		{
			CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
			for ( int i=0; i<survivors->GetNumPlayers(); ++i )
			{
				CTerrorPlayer *player = ToTerrorPlayer( survivors->GetPlayer( i ) );
				if ( !player->IsAlive() )
				{
					if ( player->GetTeamNumber() == TEAM_SURVIVOR )
					{
						player->State_Transition( STATE_ACTIVE );
						player->Spawn();
						player->TakeHealth( player->GetMaxHealth(), DMG_GENERIC );
					}
				}
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "materialize" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		if ( !IsGhost() )
			return true;

		MaterializeFromGhost();

		return true;
	}

	if ( FStrEq( pcmd, "ghost" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		if ( IsAlive() )
			return true;

		ZombieClassType zombieClass = ZOMBIE_HUNTER;
		if ( args.ArgC() == 2 )
		{
			zombieClass = GetZombieClassFromName( args[1] );
			if ( zombieClass != ZOMBIE_HUNTER && zombieClass != ZOMBIE_SMOKER && zombieClass != ZOMBIE_BOOMER )
			{
				zombieClass = ZOMBIE_HUNTER;
			}
		}

		SetPreSpawnClass( zombieClass );
		State_Transition( STATE_GHOST );

		if ( m_ghostSpawnClockMaxDelay <= 0 )
		{
			m_ghostSpawnClockMaxDelay = 1.0f;
			m_ghostSpawnClockCurrentDelay = m_ghostSpawnClockMaxDelay;
		}

		return true;
	}

	if ( FStrEq( pcmd, "scrimmage" ) )
	{
		if ( !sv_cheats->GetBool() || args.ArgC() < 2 )
			return true;

		float highFlow = atof( args[1] );
		float lowFlow = highFlow;
		if ( args.ArgC() > 2 )
		{
			lowFlow = atof( args[2] );
		}

		Vector pos;
		QAngle angles;
		Vector lowPos;
		QAngle lowAngles;
		float actualHighFlow = FindLineOfScrimmage( highFlow, false, &pos, &angles );
		float actualLowFlow = FindLineOfScrimmage( lowFlow, false, &lowPos, &lowAngles );
		if ( actualHighFlow > 0.0f && actualLowFlow > 0.0f )
		{
			m_lineOfScrimmagePos = pos;
			m_lineOfScrimmageAngle = angles;
			m_lineOfScrimmageFlow = actualHighFlow;
			m_rearLineOfScrimmagePos = lowPos;
			m_rearLineOfScrimmageAngle = lowAngles;
			m_rearLineOfScrimmageFlow = actualLowFlow;

			Msg( "%s has a line of scrimmage of %f/%f flow (wanted %f/%f flow)\n", GetPlayerName(), m_lineOfScrimmageFlow, m_rearLineOfScrimmageFlow, highFlow, lowFlow );
			m_scrimmageType = SCRIMMAGE_LINE;

			UpdateYardLines( 0.0f );
		}
		else
		{
			Msg( "%s ignoring line of scrimmage - can't step forward from start %f units\n", GetPlayerName(), highFlow );
			m_lineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmageFlow = 0.0f;
			m_rearLineOfScrimmagePos = vec3_origin;
			m_rearLineOfScrimmageAngle = vec3_angle;
			m_scrimmageType = SCRIMMAGE_TIMER;
		}
		return true;
	}

	if ( FStrEq( pcmd, "boom" ) )
	{
		if ( !sv_cheats->GetBool() )
		{
			return true;
		}

		CPipeBombProjectile::Create( WorldSpaceCenter(), GetAbsAngles(), GetAbsVelocity(), vec3_origin, this, 0.1f );
		return true;
	}

	if ( FStrEq( pcmd, "fire" ) )
	{
		if ( sv_cheats->GetBool() )
		{
			trace_t tr;
			UTIL_TraceLine( GetAbsOrigin() + Vector( 0, 0, 10 ), GetAbsOrigin() + Vector( 0, 0, -999999.9f ), MASK_DEFAULTPLAYERSOLID, this, COLLISION_GROUP_NONE, &tr );

			if ( !(tr.surface.flags & SURF_SKY) )
			{
				CInferno *inferno = (CInferno *)CBaseEntity::Create( "inferno", tr.endpos, QAngle( 0, 0, 0 ), NULL );
				inferno->StartBurning( tr.endpos, tr.plane.normal, vec3_origin );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "burn" ) )
	{
		if ( IsAlive() && sv_cheats->GetBool() )
		{
			Ignite( 9999.0f, false );
		}
		return true;
	}

	if ( FStrEq( pcmd, "ent_count" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			// collate ents by classname
			CUtlMap< const char *, int > entCounts;
			entCounts.SetLessFunc( CaselessStringLessThan );
			int totalCount = 0;
			CBaseEntity *ent = gEntList.FirstEnt();
			while ( ent )
			{
				const char *classname = ent->GetClassname();
				int index = entCounts.Find( classname );
				if ( index == entCounts.InvalidIndex() )
				{
					entCounts.Insert( classname, 1 );
				}
				else
				{
					entCounts[index] = entCounts[index] + 1;
				}
				++totalCount;
				ent = gEntList.NextEnt( ent );
			}

			// now print a summary
			UTIL_ResetMessageText( this );
			UTIL_MessageText( this, UTIL_VarArgs( "--- %d ents ---\n", totalCount ) );
			for ( unsigned int i=0; i<entCounts.Count(); ++i )
			{
				UTIL_MessageText( this, UTIL_VarArgs( "%d %s\n", entCounts.Element( i ), entCounts.Key( i ) ) );
			}
		}
		return true;
	}
	
	if ( FStrEq( pcmd, "taunt" ) )
	{
		if ( gpGlobals->curtime < GetNextTauntTime() )
		{
			return true;
		}
		if ( !IsAlive() || IsIncapacitated() || IsGhost() )
		{
			return true;
		}
		if ( GetTeamNumber() == TEAM_ZOMBIE  &&  !IsA( ZOMBIE_HUNTER ) )
			return true;// Temp until voice system is straightened out and new taunts are made.  People are canceling important sounds with the taunt key.

		SpeakIfAllowed( "PlayerTaunt", SPEECH_PRIORITY_MANUAL );	// handles survivors and hunters

		SetNextTauntTime( gpGlobals->curtime + tauntfrequency.GetFloat() );
		return true;
	}

	if ( FStrEq( pcmd, "choose_revive" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( args.ArgC() == 2 )
		{
			int userID = atoi( args[1] );
			CTerrorPlayer *potentialReviveTarget = ToTerrorPlayer( UTIL_PlayerByUserId( userID ) );
			if ( potentialReviveTarget )
			{
				StartReviving( potentialReviveTarget );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "choose_drag" ) )
	{
		if ( !sv_cheats->GetBool() )
			return true;

		if ( args.ArgC() == 2 )
		{
			int userID = atoi( args[1] );
			CTerrorPlayer *potentialReviveTarget = ToTerrorPlayer( UTIL_PlayerByUserId( userID ) );
			if ( potentialReviveTarget )
			{
				StartDragging( potentialReviveTarget );
			}
		}
		return true;
	}


	if ( FStrEq( pcmd, "choose_opendoor" ) || FStrEq( pcmd, "choose_closedoor" ) || FStrEq( pcmd, "choose_lockdoor" ) || FStrEq( pcmd, "choose_unlockdoor" ) )
	{
		CBaseEntity *useEntity = FindUseEntity();
		if ( !useEntity )
			return true;

		CBasePropDoor *door = dynamic_cast< CBasePropDoor * >(useEntity);
		if ( !door )
		{
			useEntity = useEntity->GetParent();
			door = dynamic_cast< CBasePropDoor * >(useEntity);
		}

		if ( door )
		{
			variant_t emptyVariant;

			if ( FStrEq( pcmd, "choose_opendoor" ) )
			{
				door->AcceptInput( "PlayerOpen", this, this, emptyVariant, FCAP_IMPULSE_USE );
			}
			else if ( FStrEq( pcmd, "choose_closedoor" ) )
			{
				door->AcceptInput( "PlayerClose", this, this, emptyVariant, FCAP_IMPULSE_USE );
			}
			else if ( FStrEq( pcmd, "choose_lockdoor" ) )
			{
				door->AcceptInput( "PlayerLock", this, this, emptyVariant, FCAP_IMPULSE_USE );
			}
			else if ( FStrEq( pcmd, "choose_unlockdoor" ) )
			{
				door->AcceptInput( "PlayerUnlock", this, this, emptyVariant, FCAP_IMPULSE_USE );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "z_abort" ) )
	{
		PlayerZombieAbortControl();

		return true;
	}
	
	if ( FStrEq( pcmd, "vocalize" ) )
	{
		if ( IsAlive() && args.ArgC() >= 2 && ShouldRunRateLimitedCommand( args ) )
		{
			// If we're incapacitated, don't spam vocalizations.  Let us stomp over ourselves
			// if we are healthy though, because we need to be able to say things quickly.
			// Also always allow PlayerHelp, so incaps can call out for teammates reliably.
			const char *whatToSay = args[1];
			char modifiers[256];
			modifiers[0] = '\0';

			bool bRequiresTimeStampValidation = true;

			if ( !IsIncapacitated() || m_vocalizeTimer.IsElapsed() || FStrEq( whatToSay, "PlayerHelp" ) )
			{
				if ( FStrEq( whatToSay, "smartlook" ) )
				{
					bRequiresTimeStampValidation = false;

					// don't speak if we've said smartlook within the last three seconds
					if ( gpGlobals->curtime < m_fLastSmartLookSpeechTime + 2.0f )
					{
						return true;
					}

					// add context to the smartlook concept depending on whether it was manually issued
					// (from +use or rosetta) or came from the client's auto-smartlook-on-timer behavior.
					// For now we assume that if there is any parameter after "smartlook", it's auto,
					// because we don't use that anywhere else and I don't want to waste perf on an
					// additional string comparison or concatenation. Much better to just return a 
					// pointer to a const literal.
					
					// Assume any additional parameter is the "auto" keyword.
					bool bSmartLookIsAuto = ( args.ArgC() > 2 );
					if( bSmartLookIsAuto )
					{
						if( *args[2] == '#' )
						{
							// This third parameter is a timestamp for a rosetta-generated smartlook, not
							// a context parameter for an automatically generated smartlook. (sjb)
							bSmartLookIsAuto = false;
						}
					}

					if ( bSmartLookIsAuto )
					{
						AssertMsg1( FStrEq( args[2], "auto" ), "vocalize smartlook had invalid parameter %s\n", args[2] );
						// don't autospeak if incapacitated (or ledge hanging).
						if ( IsIncapacitated() ) 
							return true;

						V_strncat( modifiers, "smartlooktype:auto", sizeof(modifiers) );

						// Turn the smartlook wildcard in to something intelligent and intelligible
						whatToSay = GetSmartLookConcept( NULL, modifiers, sizeof(modifiers) );
					}
					else
					{
						Q_strncat( modifiers, "smartlooktype:manual", sizeof(modifiers), COPY_ALL_CHARACTERS );

						// Turn the smartlook wildcard in to something intelligent and intelligible
						whatToSay = GetSmartLookConcept( NULL, modifiers, sizeof(modifiers) );
					}

					m_fLastSmartLookSpeechTime = gpGlobals->curtime;
				}
				else if ( FStrEq( whatToSay, "PlayerHurrah" ) )
				{
					whatToSay = GetHurrahConcept();
				}

				// This little scheme below checks the command for an argument that looks like a valid 
				// timestamp, then extracts the timestamp and compares it to server time. The vocalize
				// command is rejected if it is too old or too new.
				if( bRequiresTimeStampValidation )
				{
					if( args.ArgC() > 2 ) 
					{
						const char *pTimestamp = args[ 2 ];
						if( *pTimestamp == '#' && V_strlen( pTimestamp ) > 1 )
						{
							// Scoot past the # prefix.
							pTimestamp++;
							float timeStamp = atof(pTimestamp) / 10.0f;
							if( fabs( gpGlobals->curtime - timeStamp ) <= 2.0f )
							{
								// Only speak if this command was generated and timestamped by
								// a client within the last two seconds. This moving target 
								// makes it unlikely that anyone will ever be able to use keybinds
								// To access lines they are not intended to. Players with pings 
								// over 2000ms will have their rosettas effectively muted, but that's
								// the least of their problems. (sjb)
								SpeakIfAllowed( whatToSay, SPEECH_PRIORITY_MANUAL, modifiers );
							}
						}
					}
				}
				else
				{
					SpeakIfAllowed( whatToSay, SPEECH_PRIORITY_MANUAL, modifiers );
				}
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "motd" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) )
		{
			ShowMOTD();
		}
		return true;
	}

	if ( FStrEq( pcmd, "SkipOuttro" ) )
	{
		DevMsg( "Player %d is skipping the outtro\n", entindex() );
		if ( m_bSkippingOuttro == false )
		{
			m_bSkippingOuttro = true;

			CBaseEntity *pOuttro = gEntList.FindEntityByClassname( NULL, "env_outtro_stats" );
			if ( pOuttro )
			{
				variant_t emptyVariant;
				pOuttro->AcceptInput( "SkipStateChanged", NULL, NULL, emptyVariant, 0 );
			}
		}

		return true;
	}

	if ( ( FStrEq( pcmd, "PZEndGameYes" ) || FStrEq( pcmd, "PZEndGameNo" ) ) && TerrorGameRules()->HasPlayerControlledZombies() )
	{
		if ( m_PZEndGameVote == kPZEndGamePanelVote_None )
		{
			m_PZEndGameVote = FStrEq( pcmd, "PZEndGameYes" ) ? kPZEndGamePanelVote_Yes : kPZEndGamePanelVote_No;

			Msg("Player %d has voted %s on the rematch.\n", entindex(), m_PZEndGameVote == kPZEndGamePanelVote_Yes ? "Yes" : "No" );

			CSingleUserRecipientFilter user( this );
			user.MakeReliable();
			UserMessageBegin( user, "PZEndGamePanelVoteRegisteredMsg" );
				WRITE_BYTE( m_PZEndGameVote == kPZEndGamePanelVote_Yes );
			MessageEnd();

			CBaseEntity *pOuttro = gEntList.FindEntityByClassname( NULL, "env_outtro_stats" );
			if ( pOuttro )
			{
				variant_t emptyVariant;
				pOuttro->AcceptInput( "SkipStateChanged", NULL, NULL, emptyVariant, 0 );
			}
		}

		return true;
	}

	if ( FStrEq( pcmd, "host_validate_session" ) )
	{
		engine->HostValidateSession();
		return true;
	}

	return BaseClass::ClientCommand( args );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PlayerZombieAbortControl()
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( IsGhost() )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			WarpGhostToInitialPosition();
			return;
		}

		HighestFlowDistance highest;
		ForEachTerrorPlayer( highest );

		if ( highest.m_player )
		{
			// Ideally, spawn near the lead survivor
			Vector pos = highest.m_player->GetAbsOrigin();
			if ( FindNearbySpawnSpot( this, &pos, TEAM_ZOMBIE, false, 100.0f ) )
			{
				SetAbsOrigin( pos );
			}
			else
			{
				FindNearbySpawnSpot( this, &pos, TEAM_ZOMBIE, false, 1000.0f );
				SetAbsOrigin( pos );
			}

			QAngle angles;
			VectorAngles( highest.m_player->GetAbsOrigin() - GetAbsOrigin(), angles );
			SnapEyeAngles( angles );
		}
		return;
	}
	else if ( IsAlive() && m_isCulling )
	{
		MarkForRelocation();
		m_iRelocatedHealth = m_iHealth;

		if( GetCustomAbility() )
		{
			// If we have an ability, record its time left
			m_flRelocatedAbilityTime = GetCustomAbility()->GetActivationTimeRemaining();
			m_flRelocatedAbilityDuration = GetCustomAbility()->GetCountdownDuration();
		}

		State_Transition( STATE_GHOST );
	}
	/*

	THIS IS BUGGY CODE - if you take over a bot, you still get the weapon of the character you were going to spawn as
	so if you reenable this, you have to fix that bug.

	else if ( !IsAlive() && State_Get() == STATE_OBSERVER_MODE && (GetObserverMode() == OBS_MODE_CHASE || GetObserverMode() == OBS_MODE_IN_EYE) )
	{
		BossZombiePlayerBot *bot = dynamic_cast< BossZombiePlayerBot * >( GetObserverTarget() );

		if ( bot && !bot->IsA( ZOMBIE_TANK ) && bot->IsAlive() )
		{
			// Make sure no bot thinks we're going to take over from them
			FindBotSpectator findBot( this );
			ForEachTerrorPlayer( findBot );
			if ( findBot.m_survivorBot )
			{
				findBot.m_survivorBot->ResetHumanSpectator();
			}
			if ( findBot.m_zombieBot )
			{
				findBot.m_zombieBot->ResetHumanSpectator();
			}

			bot->SetHumanSpectator( this );


			// Force the take over
			ReplaceWithBot();
			TakeOverBot();

			return;
		}
	}*/
	
}

// Roll our own version of this functor without a visibility check
template< class PlayerType >
class TargetScanNotOccluded : public TargetScan< PlayerType >
{
public:
	TargetScanNotOccluded( PlayerType *me, int team, float aimTolerance = 0.01f, float maxRange = 2000.0f, float closestPointTestDistance = 50.0f, bool debug = false ) 
		: TargetScan< PlayerType >( me, team, aimTolerance, maxRange ) { }

	virtual bool IsTargetVisible( PlayerType *them ) const 
	{ 
		// Try tracing a line from our eyes to theirs
		Vector start = this->m_me->EyePosition();
		Vector end = them->EyePosition();

		trace_t tr;
		UTIL_TraceLine( start, end, MASK_DEFAULTPLAYERSOLID_BRUSHONLY, this->m_me, COLLISION_GROUP_NONE, &tr );

		if ( tr.fraction < 1.0f )
			return false;

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::GiveActiveWeapon( CTerrorPlayer *pRecipient )
{
	if ( GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( !IsAlive() || IsIncapacitated() )
		return;

	CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
	if ( !pWeapon )
		return;

	// Only weapons in this slot can be given to other players
	if ( pWeapon->GetSlot() != WEAPON_SLOT_PAINPILLS )
		return;

	const float MaxDot = 0.7f;
	const float MaxRange = 256.0f;
	TargetScanNotOccluded< CTerrorPlayer > scan( this, TEAM_SURVIVOR, 1.0f - MaxDot, MaxRange );
	ForEachSurvivor( scan );
	CTerrorPlayer *scanResultTarget = pRecipient; // Start with the passed in player as a baseline

	// Since TargetScan collects all potential recipients in the dot/range limits, scan through for
	// any that are close and near the eye vector, to prevent tossing to a farther recipient who
	// happens to have the best dot product.
	Vector forward;
	EyeVectors( &forward );
	float closestRangeSqr = Sqr( 128.0f );
	const float IdealDistFromEyeVectorSqr = Sqr(32.0f);
	for ( int i=0; i<scan.GetAllTargets().Count(); ++i )
	{
		CTerrorPlayer *player = scan.GetAllTargets()[i];

		if ( player->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) != NULL )
			continue;

		float rangeSqr = (player->EyePosition() - EyePosition()).LengthSqr();
		if ( rangeSqr < closestRangeSqr )
		{
			Vector start = EyePosition();
			Vector end = start + forward * MaxRange;
			float distToEyeVectorSqr = CalcDistanceSqrToLine( player->EyePosition(), start, end );
			if ( distToEyeVectorSqr <= IdealDistFromEyeVectorSqr )
			{
				scanResultTarget = player;
				closestRangeSqr = rangeSqr;
			}
		}
	}

	// Nothing valid, even passed in!
	if ( scanResultTarget == NULL )
		return;

	CTerrorWeapon *dupe = assert_cast< CTerrorWeapon * >(scanResultTarget->Weapon_GetSlot( pWeapon->GetSlot() ));
	if ( dupe )
	{
		// Don't give him a dupe!
		return;
	}

	ThrowWeapon( pWeapon, scanResultTarget, 512 );
	pWeapon->OnDropped( this, scanResultTarget );
	OnOfferVocalized( pWeapon, NULL, false );
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WantsMOTD( void ) const
{
	if ( CTerrorGameRules::IsVersusMode() && TheDirector && TheDirector->GetMapNumber() > 0 )
	{
		return false;
	}

	// Don't show host details on listen servers
	if ( engine->IsDedicatedServer() == false )
		return false;

	return (IsPC() && !IsTransitioned() && motd_enabled.GetBool() );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ShowHostDetails( void )
{
	if ( IsBot() )
		return;

	// Don't show host details on listen servers
	if ( engine->IsDedicatedServer() == false )
		return;

	// don't attempt to show the host if we have no message to show
	if ( !g_pStringTableInfoPanel || g_pStringTableInfoPanel->FindStringIndex("hostfile") == INVALID_STRING_INDEX )
		return;

	KeyValues *data = new KeyValues("data");
	data->SetString( "title", "#L4D_MOTD" );	// info panel title
	data->SetString( "type", "1" );			// show userdata from stringtable entry
	data->SetString( "msg",	"hostfile" );	// use this stringtable entry

	ShowViewPortPanel( PANEL_INFO, true, data );

	data->deleteThis();
}

//--------------------------------------------------------------------------------------------------------
const char * CTerrorPlayer::GetSmartLookConcept( CBaseEntity *pointingAtEntity /*= NULL*/, char *pszModifiersOut /*= NULL*/, int iModifiersSize /*= 0*/ )
{
	// Figure out what kind of thing we are pointing at and pick a sound based on that.
	const char *pszReturn = "PlayerLook";

	// If the find hasn't already been done by the caller, do it here.
	if ( !pointingAtEntity )
	{
		// First try the robust FindUseEntity.  It is best at finding useable things.
		pointingAtEntity = FindUseEntity(PLAYER_SMARTLOOK_RADIUS);
	}

	if ( pointingAtEntity )
	{
		const char *pszWeaponName = GetResponseRulesNameFromEntity( pointingAtEntity );
		if ( pszWeaponName )
		{
			pszReturn = "PlayerSpotWeapon";	// covers ammo too
			V_strncat( pszModifiersOut, ",weaponname:", iModifiersSize );
			V_strncat( pszModifiersOut, pszWeaponName, iModifiersSize );
		}
	}

	if ( FStrEq( pszReturn, "PlayerLook" ) ) // No use entity
	{
		fogparams_t fog;
		GetFogParams( &fog );
		float maxRange = (fog.enable) ? fog.end * SurvivorFogVocalizePercent.GetFloat() : 8192.0f;

		const float aimTolerance = 0.3f;
		TargetScan< CBaseCombatCharacter > targetScan( this, TEAM_ZOMBIE, aimTolerance, maxRange );
		ForEachActor( targetScan );
		
		CBaseCombatCharacter *pointedAt = targetScan.GetTarget();
		if ( pointedAt )
		{
			CTerrorPlayer *infectedPlayer = ToTerrorPlayer( targetScan.GetTarget() );
			Infected *infectedNextBot = (infectedPlayer) ? NULL : dynamic_cast< Infected * >( targetScan.GetTarget() );

			ZombieClassType zombieClass = ZOMBIE_NORMAL;
			if ( infectedPlayer )
				zombieClass = infectedPlayer->GetClass();
			else if ( infectedNextBot )
				zombieClass = infectedNextBot->GetClass();

			if ( zombieClass != ZOMBIE_NORMAL )
			{
				pszReturn = "PlayerWarnSpecial";
				V_strncat( pszModifiersOut, ",SpecialType:", iModifiersSize );

				V_strncat( pszModifiersOut, ZombieClassName(zombieClass), iModifiersSize );
			}
			else
			{
				// Check for uncommon commons
				const char * const pszUncommonname = UncommonGenderToString( infectedNextBot->GetGender() );
				if ( pszUncommonname[0] )
				{
					pszReturn = "PlayerWarnSpecial";
					V_strncat( pszModifiersOut, ",SpecialType:", iModifiersSize);
					V_strncat( pszModifiersOut, pszUncommonname, iModifiersSize );
				}
				else
				{
					// Commons need to be running at you to comment
					Vector eyeForward;
					QAngle eyeAngles = EyeAngles();
					AngleVectors(eyeAngles, &eyeForward);
					Vector theirVelocity = pointedAt->GetAbsVelocity();
					float theirSpeedSquared = theirVelocity.LengthSqr();
					theirVelocity.NormalizeInPlace();

					// If they are moving towards us at at least 141ish
					if ( (DotProduct(theirVelocity, eyeForward) < -0.3) && (theirSpeedSquared >= 20000.0f) )
					{
						pszReturn = "PlayerIncoming";
					}
				}
			}
		}

		// If we're not spotting anything else, look for the ground nearby
		if ( FStrEq( pszReturn, "PlayerLook" ) )
		{
			trace_t tr;
			Vector eyeForward;
			QAngle eyeAngles = EyeAngles();
			AngleVectors( eyeAngles, &eyeForward );
			Vector startPos = EyePosition();
			Vector endPos = startPos + (1024.0f * eyeForward);
			MDLCACHE_CRITICAL_SECTION();
			UTIL_TraceLine( startPos, endPos, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

			// if we're looking at an open door, tell others to close/lock it
			if ( tr.m_pEnt && FClassnameIs( tr.m_pEnt, "func_door*" ) )
			{
				CBaseDoor *door = dynamic_cast<CBaseDoor *>(tr.m_pEnt);

				if ( door && !door->m_bLocked )
				{
					return "PlayerLockTheDoor";
				}
			}

			if ( tr.m_pEnt && FClassnameIs( tr.m_pEnt, "prop_door*" ) )
			{
				CBasePropDoor *door = dynamic_cast<CBasePropDoor *>(tr.m_pEnt);

				if ( door && !door->IsDoorLocked() )
				{
					return "PlayerLockTheDoor";
				}
			}

			const float nearFraction = 0.2f;
			if ( tr.fraction < nearFraction )
			{
				// If looking nearby, say LookHere.  
				pszReturn = "PlayerLookHere";
			}
		}
	}

	return pszReturn;
}


//--------------------------------------------------------------------------------------------------------
const char * CTerrorPlayer::GetHurrahConcept( void )
{
	// Figure out what kind of thing we are pointing at and pick a sound based on that.
	const int stringSize = 32;
	static char returnString[ stringSize ] = "PlayerHurrah";
	Q_strncpy( returnString, "PlayerHurrah", 32 );

	fogparams_t fog;
	GetFogParams( &fog );
	float maxRange = (fog.enable) ? fog.end * SurvivorFogVocalizePercent.GetFloat() : 8192.0f;

	const float aimTolerance = 0.1f;
	TargetScan< CTerrorPlayer > targetScan( this, TEAM_SURVIVOR, aimTolerance, maxRange );
	ForEachSurvivor( targetScan );
		
	CTerrorPlayer *pointedAt = targetScan.GetTarget();
	if ( pointedAt )
	{
		V_strncpy( returnString, "PlayerNiceJob", stringSize );
	}

	return returnString;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetDesiredCharacter( SurvivorCharacterType character )
{
	m_desiredCharacter = character;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns true if the selection has been handled and the player's menu can be closed, or
 * false if the menu should be displayed again
 */
bool CTerrorPlayer::HandleCommand_JoinTeam( int team, SurvivorCharacterType character /* = INVALID_SURVIVOR_CHARACTER */, bool ignoreTeamLimit /* = false */ )
{
	// pcarter - Player asked to join the team they're already on.  If we
	//           don't early out here, they may switch teams unintentionally.
	if( GetTeamNumber() == team )
	{
		return true;
	}
	if ( !GetGlobalTeam( team ) )
	{
		Warning( "HandleCommand_JoinTeam( %d ) - invalid team index.\n", team );
		return false;
	}

	if ( team == TEAM_L4D1_SURVIVOR && !IsBot() )
		return false;

	if ( !TheTerrorNavMesh()->IsFlowValid() )
	{
		// flow is broken - make sure everyone knows it
		const char *errorMsg = "ERROR: FLOW IS BROKEN - DIRECTOR CANNOT POPULATE WORLD";
		ClientPrint( this, HUD_PRINTCENTER, errorMsg );
		ClientPrint( this, HUD_PRINTTALK, errorMsg );
	}

	// leave the nav mesh
	ClearLastKnownArea();

	bool wantsToPlay = false;

	if ( ( team == TEAM_SURVIVOR || team == TEAM_ZOMBIE ) && !ignoreTeamLimit )
	{
		if ( ZombieRestrictTeamChange.GetBool() )
		{
			// try to put the human in the survivor team, otherwise fall over into zombies
			if ( !TheDirector->IsTeamFull ( TEAM_SURVIVOR, CDirector::ALL_PLAYERS ) )
			{
				team = TEAM_SURVIVOR;
			}
			else if ( !TheDirector->IsTeamFull ( TEAM_ZOMBIE, CDirector::HUMAN_ONLY ) )
			{
				team = TEAM_ZOMBIE;
				CommitSuicide();

				ResetClassSpawnSystem();
				m_timeOfDeath = 0.0f;	
			}
			else
			{
				team = TEAM_SPECTATOR;
				wantsToPlay = true;
			}
		}
		else
		{
			if ( character != INVALID_SURVIVOR_CHARACTER && !IsBot() )
			{
				// If we're explicitly choosing a team+character, don't swap teams
				if ( TheDirector->IsTeamFull( team, CDirector::HUMAN_ONLY ) )
				{
					return false;
				}
			}
			else
			{
				// allow players to join any team, but fall back to the opposite team if the desired team is full
				if ( TheDirector->IsTeamFull ( team, (team == TEAM_SURVIVOR) ? CDirector::ALL_PLAYERS : (IsBot()) ? CDirector::ALL_PLAYERS_PLUS_TANK : CDirector::HUMAN_ONLY ) )
				{
					team = (team == TEAM_SURVIVOR) ? TEAM_ZOMBIE : TEAM_SURVIVOR;
				}

				// make sure the fallback team has room
				if ( TheDirector->IsTeamFull ( team, (team == TEAM_SURVIVOR) ? CDirector::ALL_PLAYERS : (IsBot()) ? CDirector::ALL_PLAYERS_PLUS_TANK : CDirector::HUMAN_ONLY ) )
				{
					if ( GetTeamNumber() == TEAM_UNASSIGNED )
					{
						team = TEAM_SPECTATOR;
						wantsToPlay = true;
					}
					else
					{
						team = GetTeamNumber();
						wantsToPlay = (team == TEAM_SPECTATOR);
					}
				}
			}

			if ( team == TEAM_ZOMBIE && GetTeamNumber() != TEAM_ZOMBIE )
			{
				if ( IsAlive() )
				{
					m_didAbort = true;
					m_surpressDeathMessage = true;
				}
				ResetClassSpawnSystem();
				m_timeOfDeath = 0.0f;	
			}
		}
	}

	SetDesiredCharacter( character );

	if ( character != INVALID_SURVIVOR_CHARACTER )
	{
		if( GetTeamNumber() == team )
		{
			return true;
		}
	}

	ChangeTeam( team );

	// this has to occur after team is joined, so SetCharacter() can look at it
	if ( IsASurvivorTeam( team ) )
	{
		// Choose a new model
		SurvivorCharacterType character = ChooseSurvivorCharacter( m_desiredCharacter );
		m_iClass = (int)character + FIRST_T_CLASS;
		const char *pszModelName = GetSurvivorModelName( character );
		UTIL_LogPrintf( "(SKIN) Survivor %s changed model from %s to %s via HandleCommand_JoinTeam\n",
			GetPlayerName(), STRING( GetModelName() ), pszModelName );
		SetModel( pszModelName );
		SetCharacter( character );
	}

	SetWantsToPlay( wantsToPlay );
	ShowViewPortPanel( PANEL_TAKEOVER_SURVIVOR_BAR, false );

	UpdateTeamDesired();

	return true;
}

//--------------------------------------------------------------------------------------------------------
class FindUsedTeamDesiredSurvivorSlots
{
public:
	FindUsedTeamDesiredSurvivorSlots()
	{
		for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; ++i )
		{
			m_survivorAvailable[i] = true;
		}
	}

	bool operator()( CTerrorPlayer *player )
	{
		int team = TEAM_UNASSIGNED;
		SurvivorCharacterType character = NUM_SURVIVOR_CHARACTERS;

		KeyValues *pPlayerAvatarInfo = TheDirector->PlayerAvatarGet( player->edict() );
		TheDirector->PlayerAvatarUnpack( pPlayerAvatarInfo, team, character );
		
		if ( team == TEAM_SURVIVOR && character < NUM_SURVIVOR_CHARACTERS )
		{
			m_survivorAvailable[character] = false;
		}

		return true;
	}

	SurvivorCharacterType GetFreeSurvivor() const
	{
		for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; ++i )
		{
			if ( m_survivorAvailable[i] )
			{
				return static_cast< SurvivorCharacterType >( i );
			}
		}
		return INVALID_SURVIVOR_CHARACTER;
	}

private:
	bool m_survivorAvailable[ NUM_SURVIVOR_CHARACTERS ];
};

//--------------------------------------------------------------------------------------------------------
// Update the client's team desired if needed, should only be called when player
// manually changes teams.  Handles the versus mode flip as well
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateTeamDesired()
{
	if ( IsBot() )
		return;

	int oldTeam = TEAM_UNASSIGNED;
	SurvivorCharacterType oldCharacter = INVALID_SURVIVOR_CHARACTER;

	KeyValues *pPlayerAvatarInfo = TheDirector->PlayerAvatarGet( edict() );
	TheDirector->PlayerAvatarUnpack( pPlayerAvatarInfo, oldTeam, oldCharacter );

	int newTeam = GetTeamNumber();
	SurvivorCharacterType newCharacter = GetCharacter();

	if ( TheDirector->AreTeamsFlipped() )
	{
		// If we're switched, we want to set the team_desired based on the opposite team
		if ( newTeam == TEAM_SURVIVOR )
		{
			newTeam = TEAM_ZOMBIE;
		}
		else if ( newTeam == TEAM_ZOMBIE )
		{
			newTeam = TEAM_SURVIVOR;
		}

		if ( newTeam == TEAM_SURVIVOR )
		{
			// If the original team was team survivor, we need to find a free survivor to use
			// Look through the team desired of each of the clients and find a survivor that isn't in use
			FindUsedTeamDesiredSurvivorSlots freeCharacterFinder;
			ForEachTerrorPlayer( freeCharacterFinder );

			newCharacter = freeCharacterFinder.GetFreeSurvivor();
		}
	}

	if ( newTeam == oldTeam && newCharacter == oldCharacter )
	{
		return; // No change
	}
	if ( !pPlayerAvatarInfo )
	{
		return;	// Nothing to update
	}

	// Now update the team desired
	pPlayerAvatarInfo->SetString( "team", GetTeamName( newTeam ) );

	if ( newTeam == TEAM_ZOMBIE )
	{
		// When playing on zombie team we preserve which survivor which a player played
		// pPlayerAvatarInfo->SetString( "avatar", GetTeamName( newTeam ) );
	}
	else if ( newTeam == TEAM_SURVIVOR && newCharacter != INVALID_SURVIVOR_CHARACTER )
	{
		pPlayerAvatarInfo->SetString( "avatar", SurvivorCharacterName( newCharacter ) );
	}
	else
	{
		Assert( 0 ); // Vitaliy: this basically means that our player has changed team
		// to something strange and we cannot update lobby based on this information
		DevWarning( "CTerrorPlayer::UpdateTeamDesired error ( team %d : character %d )\n", newTeam, newCharacter );
		return;
		// -- pPlayerAvatarInfo->SetString( "avatar", "infected" );
	}

	// Tell client to update his avatarinfo info too
	if ( !CTerrorGameRules::IsTeamOnTeamMode() )
	{
		// In team-on-team game mode clients are not allowed to change teams on the server!
		engine->ClientCommandKeyValues( edict(), pPlayerAvatarInfo->MakeCopy() );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::PassesObserverFilter( const CBaseEntity *entity )
{
	// Don't observe anyone while respawning...
	if ( m_lifeState == LIFE_RESPAWNABLE )
		return false;

	const CTerrorPlayer *player = ToTerrorPlayer( entity );
	if ( player && player->IsGhost() )
		return false;

	if ( !IsNetClient() )
		return true;

	const char *filter = NULL;
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		filter = spec_filter_infected.GetString();
	}
	else if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		filter = spec_filter_survivors.GetString();
	}
	else
	{
		filter = spec_filter.GetString();
	}

	if ( !entity || !filter )
		return true;

	if ( FStrEq( filter, "human" ) )
	{
		LivePlayerCounter liveHumans( TEAM_ANY, LivePlayerCounter::EXCLUDE_BOTS );
		ForEachPlayer( liveHumans );
		if ( !liveHumans.GetCount() )
		{
			return true; // no humans, so spectate bots
		}

		return player && !player->IsBot();
	}
	else if ( FStrEq( filter, "bot" ) )
	{
		LivePlayerCounter livePlayers( TEAM_ANY );
		LivePlayerCounter liveHumans( TEAM_ANY, LivePlayerCounter::EXCLUDE_BOTS );
		ForEachPlayer( livePlayers );
		ForEachPlayer( liveHumans );
		if ( liveHumans.GetCount() == livePlayers.GetCount() )
		{
			return true; // no bots, so spectate humans
		}

		return player && player->IsBot();
	}
	else if ( FStrEq( filter, "survivor" ) )
	{
		LivePlayerCounter liveSurvivors( TEAM_SURVIVOR );
		ForEachPlayer( liveSurvivors );
		if ( !liveSurvivors.GetCount() )
		{
			return true; // no survivors, so spectate PZs
		}

		return player && player->GetTeamNumber() == TEAM_SURVIVOR;
	}
	else if ( FStrEq( filter, "infected" ) )
	{
		LivePlayerCounter livePZs( TEAM_ZOMBIE );
		ForEachPlayer( livePZs );
		if ( !livePZs.GetCount() )
		{
			return true; // no PZs, so spectate survivors
		}

		return player && player->GetTeamNumber() == TEAM_ZOMBIE;
	}
	else
	{
		return true;
	}
}



//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetTimeFriendInFOV( CTerrorPlayer *player ) const
{
	if ( !IsAlive() )
		return -1.0f;

	if ( GetTeamNumber() != TEAM_SURVIVOR )
		return -1.0f;

	SurvivorCharacterType character = player->GetCharacter();
	if ( character == INVALID_SURVIVOR_CHARACTER || character == GetCharacter() )
		return -1.0f;

	return m_visibleSurvivorTimer[ character ].GetElapsedTime();
}



//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetPushEntity( CBaseEntity *pushEntity ) 
{ 
	m_pushEntity = pushEntity;
	if ( m_pushEntity.Get() != NULL )
	{
		m_pushDistance = 32.0f;//GetCurrentPushDistance();
	}
}


//--------------------------------------------------------------------------------------------------------
class CTerrorUsePushFilter : public CTraceFilterEntitiesOnly
{
public:
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );

		// Static prop case...
		if ( !pEntity )
			return false;

		// Only impact on physics objects
		if ( !pEntity->VPhysicsGetObject() )
			return false;

		if ( pEntity->GetMoveType() != MOVETYPE_VPHYSICS )
			return false;

		const float MassLimit = 35.0f;
		const float SizeLimit = 128.0f;
		return !CBasePlayer::CanPickupObject( pEntity, MassLimit, SizeLimit );
	}
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PlayerUse( CBaseEntity *pUseEntity )
{
	bool useButtonPressed = (m_afButtonPressed & IN_USE) != 0;

	if ( !IsAlive() || ( !IsOnASurvivorTeam() ) )
	{
		// PZ ghosts can move closer to the survivors by pressing their use key
		if ( GetTeamNumber() == TEAM_ZOMBIE && useButtonPressed )
		{
			PlayerZombieAbortControl();
		}

		SetPushEntity( NULL );
		BaseClass::PlayerUse( pUseEntity );
		return;
	}

	// push objects in turbo physics mode 	
	bool otherButtonPressed = (m_afButtonPressed & (IN_USE|IN_ATTACK|IN_ATTACK2|IN_JUMP)) != 0;
	bool onGround = GetGroundEntity() != NULL;
	if ( ( !onGround || useButtonPressed || otherButtonPressed ) && GetPushEntity() )
	{
		// release our pushed entity
		SetPushEntity( NULL );
		return;
	}

	if ( ZombiePush.GetBool() && useButtonPressed && sv_turbophysics.GetBool() && CanAttack() && !IsImmobilized() )
	{
		Vector forward;
		EyeVectors( &forward, NULL, NULL );

		if ( GetPushEntity() )
		{
			Vector objForward = GetPushEntity()->WorldSpaceCenter() - EyePosition();
			objForward.NormalizeInPlace();
			if ( objForward.Dot( forward ) < 0 )
			{
				SetPushEntity( NULL );
			}
			else
			{
				forward = objForward;
			}
		}

		trace_t tr;
		// Search for objects in a sphere (tests for entities that are not solid, yet still useable)
		Vector searchCenter = EyePosition();

		CTerrorUsePushFilter filter;
		UTIL_TraceLine( searchCenter, searchCenter + forward * 96.0f, MASK_SOLID, &filter, &tr );

		// try the hit entity if there is one, or the ground entity if there isn't.
		CBaseEntity *entity = tr.m_pEnt;

		if (entity && entity->VPhysicsGetObject() )
		{
			IPhysicsObject *pObj = entity->VPhysicsGetObject();

			if ( pObj )
			{
				if ( entity != GetPushEntity() )
				{
					SetPushEntity( entity );
				}

				DoAnimationEvent( PLAYERANIMEVENT_CUSTOMACTIVITY, ACT_PUSH );
				return;
			}
		}
	}

	if ( GetPushEntity() )
		return;

	// NOTE: Optimization
	// This check avoids an unnecessary per-frame per-player call to FindUseEntity
	// It relies on the fact that the vocalizer::OnUse doesn't do anything unless
	// IN_USE is pressed
	if ( useButtonPressed )
	{
		if ( !pUseEntity )
		{
			// Carried props may perform an action when the use button is pressed
			CTerrorWeapon *weapon = GetActiveTerrorWeapon();
			if ( weapon && weapon->IsDroppedWhenHolstered() )
			{
				if ( weapon->UseAction() )
					return;
			}
		}

		if ( !pUseEntity )
		{
			pUseEntity = FindUseEntity();
		}
		if ( !pUseEntity )
		{
			if ( m_vocalizer->OnUse() )
			{
				// consumed the +use
				return;
			}
		}
	}
	SetPushEntity( NULL );
	BaseClass::PlayerUse( pUseEntity );

	if ( useButtonPressed && pUseEntity == NULL )
	{
		// if use button was pressed, and we didn't pick up anything, and we are holding the gascan fake weapon, drop the gas can.  Just switch
		// away from the weapon which will cause us to convert it to a phys object and drop it.
		CTerrorWeapon *weapon = GetActiveTerrorWeapon();
		if ( weapon && weapon->IsDroppedWhenHolstered() )
		{
			SwitchToNextBestWeapon( weapon );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnUseEntity( CBaseEntity *pEntity, USE_TYPE useType )
{
	if ( pEntity && IsOnASurvivorTeam() )
	{
		MEM_ALLOC_CREDIT();
		TheTutor().OnUseEntity( pEntity );

		if ( pEntity->IsPlayer() )
			return;

		if ( IsReloading() )
			return;

		if ( IsUsingMountedWeapon() )
			return;

		DoAnimationEvent( PLAYERANIMEVENT_PICKUP_ITEM );

		IGameEvent *event = gameeventmanager->CreateEvent( "player_use" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "targetid", pEntity->entindex() );
			gameeventmanager->FireEvent( event );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Touch( CBaseEntity *other )
{
	// GiveNamedItem( "weapon_*" )...
	// The weapon touches the player, so it becomes owned by the player.  Then, it chains
	// into parent->Touch( other ).  'parent' is now the touching player, or 'other'.
	if ( other == this )
	{
		return;
	}

	m_vocalizer->OnTouch( other );

	// allow abilities to respond to contact
	if ( other )
	{
		CBaseAbility *ability = GetCustomAbility();
		if ( ability )
		{
			ability->OnTouch( other );
		}
	}

//	NDebugOverlay::HorzArrow( WorldSpaceCenter(), WorldSpaceCenter() + 50.0f * GetMovementCollisionNormal(), 1.0f, 255, 255, 0, 255, true, 5.0f );

	BaseClass::Touch( other );
}

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::TakeHealth( float flHealth, int bitsDamageType )
{
	// we are no longer "about to die"
	m_isGoingToDie = false;

	// Healing resets our revive count
	if ( IsOnASurvivorTeam() && IsOnThirdStrike() )
		StopTrackedSound( "Player.Heartbeat" );
	m_currentReviveCount = 0;
	m_bIsOnThirdStrike = false;

	return BaseClass::TakeHealth( flHealth, bitsDamageType );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnShovedBySurvivor( CTerrorPlayer *survivor, const Vector &input_damageForce )
{
	auto runOriginal = [&]( const Vector &damageForce ) -> void
	{
	if ( IsPlayingDeathAnim() )
		return;

	// we have a special case when the person who was pounced is the person who did the shoving.
	bool wasPounceVictim = survivor && survivor->IsPounceVictim();

	StopRevivingSomeone( STOP_REVIVING_SOUND );

	const float MaxForce = 100.0f; // don't allow insane values from grenade explosions etc
	Vector scaledDamageForce = damageForce;
	if ( scaledDamageForce.IsLengthGreaterThan( MaxForce ) )
	{
		scaledDamageForce.NormalizeInPlace();
		scaledDamageForce *= MaxForce;
	}

	QAngle staggerAngles;
	Vector dir = scaledDamageForce;
	dir.z = 0;
	dir.NormalizeInPlace();
	m_staggerDir = dir;
	VectorAngles( m_staggerDir, staggerAngles );

	float staggerTime = ZombieHulkMaxStaggerDuration.GetFloat();
	QAngle eyeAngles = EyeAngles();
	float yawDelta = AngleNormalize( eyeAngles[YAW] - staggerAngles[YAW] );

	int iStaggerType = 1;

	if ( yawDelta <= 45 && yawDelta >= -45 )
	{
		iStaggerType = 0;
	}
	else if ( yawDelta > 45 && yawDelta < 135 )
	{
		iStaggerType = 3;
	}
	else if ( yawDelta < -45 && yawDelta > -135 )
	{
		iStaggerType = 2;
	}

	// Pouncing someone that knocks us off pushes us up and over.
	if ( wasPounceVictim && IsA( ZOMBIE_HUNTER ) )
	{
		iStaggerType = 0;
	}

	m_staggerDist = ZombieHulkMaxStaggerDistance.GetFloat();
	m_staggerStart = GetAbsOrigin();
	m_isAttemptingToPounce = false;
	bool doStagger = false;

	if ( !m_bCommentaryStatueMode )
	{
		if ( GetGroundEntity() == NULL )
		{
			// Queue our stagger
			m_iQueuedStaggerType = iStaggerType;
			SetShoveForce( scaledDamageForce );
			SetResponsibleForAirMovement( survivor );
			SetGroundEntity( NULL );
		}
		else
		{
			DoAnimationEvent( PLAYERANIMEVENT_STAGGER, iStaggerType );

			GetPlayerAnimState()->ClearAccumulatedMotion();
			doStagger = true;
		}
	}

	// We need to be setting the stagger time after we set the new activity.
	if ( IsA( ZOMBIE_TANK ) )
	{
		color32_s color = { 255, 0, 0, ZombieHulkStaggerFadeAlpha.GetInt() };
		const float fadeTime = ZombieHulkStaggerFadeDuration.GetFloat();
		UTIL_ScreenFade( this, color, fadeTime, 0.0f, FFADE_IN );
	}
	else
	{
		// If we were just shoved by someone that we pounced then they don't get to stun us!
		if( wasPounceVictim && CTerrorGameRules::HasPlayerControlledZombies() )
		{
			staggerTime = ZombieHunterPounceStaggerDuration.GetFloat();
		}
		else
		{
			staggerTime = ZombieMaxStaggerDuration.GetFloat();
		}
	}

	if( doStagger )
	{
		OnStunned( staggerTime );
		m_staggerTimer.Start( staggerTime );
	}

	DoAnimationEvent( PLAYERANIMEVENT_ATTACK_CANCEL );	// Cancel any in-progress throw/punch anims

	CBaseAbility *ability = GetCustomAbility();
	if ( ability && IsA( ZOMBIE_TANK ) )
	{
		ability->OnStunned( ZombieHulkMaxStaggerDuration.GetFloat() );
	}
	else if ( ability && ( IsA( ZOMBIE_HUNTER ) || IsA( ZOMBIE_JOCKEY ) ) )
	{
		ability->OnStunned( 0.5f );
	}

	if ( !wasPounceVictim && ( IsA( ZOMBIE_HUNTER ) || IsA( ZOMBIE_SMOKER ) ) )
	{
		m_bashedStart = gpGlobals->curtime;
	}

	m_shoveTimes.AddToTail( gpGlobals->curtime );

	if ( GetTeamNumber() == TEAM_ZOMBIE && IsSpecialType( GetClass() ) )
	{
		if ( m_shoveTimes.Count() >= m_shoveMaxCount )
		{
			trace_t trace;
			memset( &trace, 0, sizeof( trace_t ) );

			// Fill in the trace with some data!
			Vector vecOrigin = WorldSpaceCenter();
			VectorCopy( vecOrigin, trace.startpos );
			VectorCopy( vecOrigin, trace.endpos );
			VectorCopy( dir, trace.plane.normal );
			trace.plane.normal.Negate();
			trace.plane.dist = DotProduct( trace.plane.normal, vecOrigin );
			trace.plane.type = PLANE_ANYZ;
			trace.plane.signbits = SignbitsForPlane( &trace.plane );
			trace.contents = CONTENTS_MONSTER;
			trace.m_pEnt = this;

			CTakeDamageInfo damageInfo( this, survivor, 250.0f, DMG_CLUB );
			CalculateMeleeDamageForce( &damageInfo, dir, survivor->Weapon_ShootPosition(), 0.2f );
			ClearMultiDamage();
			DispatchTraceAttack( damageInfo, dir, &trace ); 
			ApplyMultiDamage();
		}
		else
		{
			CTakeDamageInfo damageInfo( this, survivor, 250.0f, DMG_CLUB );
			EmitInfectedPainSound(damageInfo);
		}
	}
	};
	if ( Named::CTerrorPlayer_OnShovedBySurvivor.m_Listener )
	{
		Vector damageForce = input_damageForce;
		return Named::CTerrorPlayer_OnShovedBySurvivor.Invoke( [&]() { return runOriginal( damageForce ); },
			this, survivor, damageForce );
	}
	return runOriginal( input_damageForce );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnShovedByLunge( CTerrorPlayer *zombie, bool stagger )
{
	return Named::CTerrorPlayer_OnShovedByLunge.Invoke( [&]() -> void
	{
	if ( IsPlayingDeathAnim() )
		return;

	if ( !zombie || !zombie->IsLunging() )
		return;

	bool isHunterInFOV;

	if ( zombie->IsA( ZOMBIE_HUNTER ) && CTerrorGameRules::HasPlayerControlledZombies() )
	{
		if ( zombie->IsAttemptingToPounce() )
		{
			// if he's pouncing, check 3 points on his bbox
			// this gives us more precision laterally, while keeping it easy to hit a ducked hunter in front of you
			isHunterInFOV = IsLookingTowards( zombie, cos( DEG2RAD( versus_shove_hunter_fov_pouncing.GetFloat() * 0.5f ) ) );
		}
		else
		{
			// normal check, only look at the WorldSpaceCenter, with a wide fov
			isHunterInFOV = IsLookingTowards( zombie->WorldSpaceCenter(), cos( DEG2RAD( versus_shove_hunter_fov.GetFloat() * 0.5f ) ) );
		}
	}
	else
	{
		isHunterInFOV = IsInFieldOfView( zombie );
	}
	bool isBashing = IsShoving();
	DevMsg( 2, "Survivor was lunged while %sfacing the hunter and %sbashing\n",
		(isHunterInFOV) ? "" : "not ", (isBashing) ? "" : "not " );
	if ( isBashing && isHunterInFOV )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "player_shoved" );

		if ( event )
		{
			event->SetInt("userid", zombie->GetUserID() );
			event->SetInt("attacker", GetUserID() ); // hurt by other player
			gameeventmanager->FireEvent( event );
		}

		Vector dir = GetAbsOrigin() - zombie->GetAbsOrigin();
		dir.NormalizeInPlace();
		zombie->OnShovedBySurvivor( this, dir );
		return;
	}

	StopUseActions();

	StopBeingRevived( STOP_REVIVING_SOUND );
	StopRevivingSomeone( STOP_REVIVING_SOUND );
	ClearUseEntity();
	SetPushEntity( NULL );

	if ( GetActiveTerrorWeapon() )
	{
		GetActiveTerrorWeapon()->SuppressHelpingHands();
	}

	if ( !m_pusher.Get() )
	{
		SpeakIfAllowed( "PlayerShoved", SPEECH_PRIORITY_NORMAL );
		if ( IsOnASurvivorTeam() && !zombie->m_isAttemptingToPounce )
		{
			zombie->OnLungedSurvivor( GetCharacter() ); // stats
		}
	}
	m_pusher = zombie;
	m_pushedTimer.Start( 3.0f );

	if ( stagger )
	{
		const float MinStaggerSpeed = SurvivorMinLungeStaggerSpeed.GetFloat();
		const float MaxStaggerSpeed = SurvivorMaxLungeStaggerSpeed.GetFloat();
		float speed = zombie ? zombie->GetAbsVelocity().Length() : 0.0f;
		if ( speed > MinStaggerSpeed )
		{
			speed = MIN( speed, MaxStaggerSpeed );
			float speedPercent = 1.0f;
			if ( MinStaggerSpeed < MaxStaggerSpeed )
			{
				speedPercent = speed / (MaxStaggerSpeed - MinStaggerSpeed);
			}

			OnKnockedDown( KNOCKDOWN_POUNCE );

			// We look at our relative positions
			Vector dir = GetAbsOrigin() - zombie->GetAbsOrigin();
			dir.NormalizeInPlace();
			
			// try to push them into the ground.
			dir.z -= 0.1f;
			dir.NormalizeInPlace();

			m_staggerDir = dir;
			m_staggerDist = SurvivorMaxLungeStaggerDistance.GetFloat() * speedPercent;
			m_staggerStart = GetAbsOrigin();

			zombie->SetShoveForce( -1.5f*m_staggerDir*m_staggerDist );
			zombie->SetResponsibleForAirMovement( this );
			zombie->SetGroundEntity( NULL );
		}
	}

//	GetIntensity()->Increase( Intensity::MODERATE );

	IGameEvent *event = gameeventmanager->CreateEvent( "lunge_shove" );
	if ( event )
	{
		event->SetInt( "userid", zombie->GetUserID() );
		event->SetInt( "victim", GetUserID() );
		gameeventmanager->FireEvent( event );
	}
	}, this, zombie, stagger );
}

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CTerrorPlayer::OnShovedByPounceLanding( CTerrorPlayer *zombie, bool stagger )
{
	return Named::CTerrorPlayer_OnShovedByPounceLanding.Invoke( [&]() -> void
	{
	if ( IsPlayingDeathAnim() )
		return;

	if ( !zombie )
		return;

	Vector damageForce = GetAbsOrigin() - zombie->GetAbsOrigin();
	damageForce.NormalizeInPlace();
	damageForce *= ZombiePounceStumbleForce.GetFloat();

	if ( IsPlayingDeathAnim() || IsPounceVictim() )
		return;

	StopUseActions();

	StopBeingRevived( STOP_REVIVING_SOUND );
	StopRevivingSomeone( STOP_REVIVING_SOUND );
	ClearUseEntity();
	SetPushEntity( NULL );

	if ( GetActiveTerrorWeapon() )
	{
		GetActiveTerrorWeapon()->SuppressHelpingHands();
	}

	const float MaxForce = 100.0f;
	Vector scaledDamageForce = damageForce;
	if ( scaledDamageForce.IsLengthGreaterThan( MaxForce ) )
	{
		scaledDamageForce.NormalizeInPlace();
		scaledDamageForce *= MaxForce;
	}

	QAngle staggerAngles;
	Vector dir = scaledDamageForce;
	dir.z = 0;
	dir.NormalizeInPlace();
	m_staggerDir = dir;
	VectorAngles( m_staggerDir, staggerAngles );

	QAngle eyeAngles = EyeAngles();
	float yawDelta = AngleNormalize( eyeAngles[YAW] - staggerAngles[YAW] );

	int iStaggerType = 1;

	if ( yawDelta <= 45 && yawDelta >= -45 )
	{
		iStaggerType = 0;
	}
	else if ( yawDelta > 45 && yawDelta < 135 )
	{
		iStaggerType = 3;
	}
	else if ( yawDelta < -45 && yawDelta > -135 )
	{
		iStaggerType = 2;
	}

	m_staggerDist = ZombieHulkMaxStaggerDistance.GetFloat();
	m_staggerStart = GetAbsOrigin();
	m_isAttemptingToPounce = false;
	bool doStagger = false;

	if ( GetGroundEntity() == NULL )
	{
		// Queue our stagger
		m_iQueuedStaggerType = iStaggerType;
		SetShoveForce( scaledDamageForce );
		SetResponsibleForAirMovement( zombie );
		SetGroundEntity( NULL );
	}
	else
	{
		DoAnimationEvent( PLAYERANIMEVENT_STAGGER, iStaggerType );

		GetPlayerAnimState()->ClearAccumulatedMotion();
		doStagger = true;
	}

	if( doStagger )
	{
		float staggerTime = ZombieMaxStaggerDuration.GetFloat();

		OnStunned( staggerTime );
		m_staggerTimer.Start( staggerTime );
	}

	DoAnimationEvent( PLAYERANIMEVENT_ATTACK_CANCEL );	// Cancel any in-progress throw/punch anims

	m_shoveTimes.AddToTail( gpGlobals->curtime );
	}, this, zombie, stagger );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStaggered( CBaseEntity *other, const Vector *staggerFrom )
{
	return Named::CTerrorPlayer_OnStaggered.Invoke( [&]() -> void
	{
	if ( IsPlayingDeathAnim() )
		return;

	if ( IsGhost() )
		return;

	// can't stumble if we're incapacitated
	if ( IsIncapacitated() )
	{
		return;
	}

	StopRevivingSomeone( STOP_REVIVING_SOUND );
	ClearUseEntity();
	SetPushEntity( NULL );

	if ( IsJockeyAttacker() )
		OnRideEnded( ToTerrorPlayer( other ) );

	if ( IsJockeyVictim() )
		GetJockeyAttacker()->OnRideEnded( ToTerrorPlayer( other ) );

	if ( IsPouncing() )
		OnPounceEnded();

	if ( IsPounceVictim() )
		GetPounceAttacker()->OnPounceEnded();

	OnPummelEnded( true, ToTerrorPlayer( other ) );

	if ( HasTongueVictim() )
		ReleaseTongueVictim();

	if ( IsTongueVictim() )
		GetTongueOwner()->ReleaseTongueVictim();

	if ( GetActiveTerrorWeapon() )
	{
		GetActiveTerrorWeapon()->SuppressHelpingHands();
	}

	if ( !m_pusher.Get() )
	{
		if ( IsOnASurvivorTeam() )
		{
			SpeakIfAllowed( "PlayerShoved", SPEECH_PRIORITY_NORMAL );
		}
	}
	m_pusher = (other) ? other->MyCombatCharacterPointer() : NULL;

	m_pushedTimer.Start( 3.0f );

	bool isDirectionSpecified = staggerFrom != NULL;
	if ( !staggerFrom )
	{
		staggerFrom = &other->GetAbsOrigin();
	}
	Vector dir = GetAbsOrigin() - *staggerFrom;
	if ( other == this && !isDirectionSpecified )
	{
		EyeVectors( &dir );
	}
	dir.NormalizeInPlace();

	QAngle staggerAngles;
	VectorAngles( dir, staggerAngles );

#if 0
	// THis old method for some reason uses the eye angles of the staggering
	// character to get the direction to stagger relative to the strike,
	// which doesn't make any sense to me (sjb)
	float yawDelta = AngleNormalize( EyeAngles()[YAW] - staggerAngles[YAW] );
#else
	float yawDelta = AngleNormalize( GetAbsAngles()[YAW] - staggerAngles[YAW] );
#endif
	if ( yawDelta <= 45 && yawDelta >= -45 )
		DoAnimationEvent( PLAYERANIMEVENT_STAGGER, 0 );
	else if ( yawDelta > 45 && yawDelta < 135 )
		DoAnimationEvent( PLAYERANIMEVENT_STAGGER, 3 );
	else if ( yawDelta < -45 && yawDelta > -135 )
		DoAnimationEvent( PLAYERANIMEVENT_STAGGER, 2 );
	else
		DoAnimationEvent( PLAYERANIMEVENT_STAGGER, 1 );

	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		m_staggerTimer.Start( ZombieMaxStaggerDuration.GetFloat() );
		m_staggerDist = ZombieHulkMaxStaggerDistance.GetFloat();
	}
	else
	{
		m_staggerTimer.Start( SurvivorMaxTongueStaggerDuration.GetFloat() );
		m_staggerDist = SurvivorMaxTongueStaggerDistance.GetFloat();

	}
	m_staggerDir = dir;
	m_staggerStart = GetAbsOrigin();

//	GetIntensity()->Increase( Intensity::HIGH );

#ifdef CLIENT_DLL
	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_L4D_STINGER_LARGE, 0, RUMBLE_FLAG_RESTART );
#endif // CLIENT_DLL
	}, this, other, staggerFrom );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptStaggerPlayer( Vector vStaggerFrom )
{
	if ( vStaggerFrom != vec3_origin )
	{
		OnStaggered( NULL, &vStaggerFrom );
	}
	else
	{
		OnStaggered( this, NULL );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnTugged( CBaseEntity *other )
{
	AssertMsg( false, "OnTugged called, deprecated.");
}


//--------------------------------------------------------------------------------------------------------
ConVar ZombiePounceDelay( "z_pounce_delay", "0", FCVAR_CHEAT );
/**
 * We lunged into the given victim
 */
void CTerrorPlayer::OnLungedInto( CTerrorPlayer *victim )
{
	bool stagger = ZombieLungePush.GetBool();
	if ( victim && victim->IsOnASurvivorTeam() )
	{
		if ( m_isAttemptingToPounce )
		{
			// Let the victim simulate up to curtime before finishing the pounce so he has a
			// fair shot at bashing us out of the air.  Crashed/stalled players get empty usercmds
			// added after a second, so this will be ugly, but won't break horribly in that case.
			victim->m_queuedPounceTime = gpGlobals->curtime + ZombiePounceDelay.GetFloat();
			victim->m_queuedPounceHunter = this;
		}
		else
		{
			victim->OnShovedByLunge( this, stagger );
		}
	}
	else
	{
		victim->OnShovedByLunge( this, stagger );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when we Lunge (or re-lunge)
 */
void CTerrorPlayer::OnLungeStart( void )
{
	OnPounceEnded();

	if ( CTerrorGameRules::HasPlayerControlledZombies() )		// only allow pounces in versus mode
	{
		m_isAttemptingToPounce = true;
	}
	else
	{
		if ( IsGhost() )
		{
			m_isAttemptingToPounce = false;
		}
		else
		{
			// if we are crouched, our lunge is a pounce
			m_isAttemptingToPounce = ( IsDucked() && !GetStaggerDir() && (m_nButtons & IN_DUCK) != 0 ) ? true : false;
			if ( IsLunging() )
			{
				m_isAttemptingToPounce = false;
			}
		}
	}

	m_pounceHealth = ZombiePounceDamageInterrupt.GetInt();

	if ( m_isAttemptingToPounce )
	{
		UTIL_LogPrintf( "%s starting a pounce, %d damage interrupts\n", GetPlayerName(), m_pounceHealth );
		CBaseCombatWeapon *weapon = GetActiveWeapon();
		if ( weapon )
		{
			weapon->SendWeaponAnim( ACT_VM_LUNGE_POUNCE );
		}

		m_pounceStartPosition = GetAbsOrigin();

		if ( m_pounceScreamTimer.GetElapsedTime() >= 1.5f || m_pounceScreamTimer.HasStarted() == false )
		{
			EmitSound( "HunterZombie.Pounce" );
			m_pounceScreamTimer.Start();
			
			RumbleEffect( RUMBLE_L4D_HUNTER_POUNCE, 0, RUMBLE_FLAG_RESTART );
		}
	}
	else
	{
		if ( !IsGhost() )
		{
			UTIL_LogPrintf( "%s starting a lunge, %d damage interrupts\n", GetPlayerName(), m_pounceHealth );
			EmitSound( "HunterZombie.Lunge" );
			
			RumbleEffect( RUMBLE_L4D_HUNTER_POUNCE, 0, RUMBLE_FLAG_RESTART );
		}
	}

	m_pounceVictim.Set( NULL );
	m_pounceAttacker.Set( NULL );
	m_lungeDurationTimer.Start();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when we land from a Lunge
 */
void CTerrorPlayer::OnLungeEnd( void )
{
	if ( m_isAttemptingToPounce )
	{
		UTIL_LogPrintf( "%s ending a pounce\n", GetPlayerName() );
		if ( !IsGhost() )
		{
			EmitSound( "HunterZombie.Pounce.Miss" );
		}
	}
	else
	{
		UTIL_LogPrintf( "%s ending a lunge\n", GetPlayerName() );
		if ( !IsGhost() )
		{
			EmitSound( "HunterZombie.LungeLand" );
		}
	}
	m_isAttemptingToPounce = false;
}


void CTerrorPlayer::OnChargeStart( void )
{
/*	if ( !IsGhost() )
	{
		EmitSound( "ChargerZombie.Charge" );
	}*/
}

void CTerrorPlayer::OnChargeEnd( void )
{
/*	if ( !IsGhost() )
	{
		EmitSound( "ChargerZombie.ChargeEnd" );
	}*/
}


//--------------------------------------------------------------------------------------------------------
static float GetZombiePounceStumbleRadius( void )
{
	// This is the only shared cvar value that needs to change for survival. 
	// It gets set in code anyway, so we're setting it here
	return ( CTerrorGameRules::IsSurvivalMode() ? 160 : ZombiePounceStumbleRadius.GetFloat() );
}

//--------------------------------------------------------------------------------------------------------
class PounceStumbleNearbySurvivors
{
	CTerrorPlayer *m_pAttacker;
	CTerrorPlayer *m_pException;
	Vector m_vecSrc;
public:
	PounceStumbleNearbySurvivors( CTerrorPlayer *pAttacker, CTerrorPlayer *exception )
	{
		m_pException = exception;
		m_pAttacker = pAttacker;
		m_vecSrc = m_pAttacker ? m_pAttacker->WorldSpaceCenter() : vec3_origin;
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		float distance = survivor->WorldSpaceCenter().DistTo( m_vecSrc  );
		const float MaxDistance = GetZombiePounceStumbleRadius();
		if ( distance < MaxDistance  && survivor != m_pException
				&& !survivor->IsIncapacitated() && survivor->IsAlive()
				&& TerrorGameRules() && TerrorGameRules()->GetAmountOfEntityVisible( m_vecSrc, survivor ) > 0.0f )
		{
			survivor->OnShovedByPounceLanding( m_pAttacker, true );
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPouncedOnSurvivor( CTerrorPlayer *victim )
{
	return Named::CTerrorPlayer_OnPouncedOnSurvivor.Invoke( [&]() -> void
	{
	if ( SurvivorNoPounceOrTongue.GetBool() || (IsInCommentaryMode() && !victim->IsBot()) )
		return;

	// Don't allow pouncing on survivors that are being pummeled by a charger
	if ( victim->IsPummelVictim() )
		return;

	// stumble nearby survivors when our pounce lands on someone
	if ( GetZombiePounceStumbleRadius() > 0 )
	{
		// Shake screen of everyone nearby
		UTIL_ScreenShake( GetAbsOrigin(), ZombiePounceShakeAmplitude.GetFloat(), 150.0, ZombiePounceShakeDuration.GetFloat(), ZombiePounceShakeRadius.GetFloat(), SHAKE_START );

		PounceStumbleNearbySurvivors stumble( this, victim );
		ForEachSurvivor( stumble );
	}

	OnPouncedSurvivor( victim->GetCharacter() );	// stats

	CDisablePredictionFiltering sendToPouncingPlayer;

	OnPounceEnded(); // just in case.

	m_pounceVictim = victim;
	m_pounceAttacker.Set( NULL );
	m_isAttemptingToPounce = false;
	m_isPouncedOnVictim = true;

	// Remove the paper-thinness of the pounce once we've landed on a survivor
	m_pounceHealth = GetMaxHealth();

	UTIL_LogPrintf( "%s pounced on %s, %d damage interrupts\n", GetPlayerName(), victim->GetPlayerName(), m_pounceHealth );

	victim->OnPouncedUpon( this );


	m_pounceDamageTimer.Start( ZombiePounceDamageDelay.GetFloat() );

	DoAnimationEvent( PLAYERANIMEVENT_HUNTER_POUNCE_LANDED );

	{
		CTerrorWeapon * RESTRICT weapon = assert_cast< CTerrorWeapon * >( GetActiveCSWeapon() );
		if ( weapon )
		{
			weapon->SendWeaponAnim( ACT_VM_POUNCE );
		}
	}

	EmitSound( "HunterZombie.Pounce.Hit" );
	m_vocalizeTimer.Start( RandomFloat( 3.0f, 4.5f ) );

	float pounceDistance = (m_pounceStartPosition - GetAbsOrigin()).AsVector2D().Length();

	IGameEvent *event = gameeventmanager->CreateEvent( "lunge_pounce" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", victim->GetUserID() );
		event->SetFloat( "distance", pounceDistance );

		gameeventmanager->FireEvent( event );
	}

	// no long-range pounces in campaign mode, but enabled for PvP
	if( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// use the 3D distance for damage
		pounceDistance = (m_pounceStartPosition - GetAbsOrigin()).Length();

		// Deal damage for long distance pounces, minimum of 1
		float damage = 1.0f;

		if ( pounceDistance > HUNTER_POUNCE_DAMAGE_RANGE_MIN )
		{
			const float maxDamage = z_hunter_max_pounce_bonus_damage.GetFloat();

			if ( pounceDistance >= HUNTER_POUNCE_DAMAGE_RANGE_MAX )
			{
				damage += maxDamage;
			}
			else
			{
				float percent = ( pounceDistance - HUNTER_POUNCE_DAMAGE_RANGE_MIN ) / ( HUNTER_POUNCE_DAMAGE_RANGE_MAX - HUNTER_POUNCE_DAMAGE_RANGE_MIN );
				damage += maxDamage * percent;
			}

			UTIL_LogPrintf( "Pounce by %s dealt %0.1f damage from a 2d distance of %.0f\n", GetPlayerName(), damage, pounceDistance );

			HitAnnouncement announcement( L4D_HIT_POUNCE_ATTACK, this, victim, NULL, true, (int)damage );
			ForEachTerrorPlayer( announcement );

			CheckForHighestDamagePounce( (int)damage );
		}

		if ( damage > 0.0f )
		{
			CTakeDamageInfo damageInfo( this, this, damage, DMG_CRUSH );
			CalculateMeleeDamageForce( &damageInfo, GetAbsVelocity(), Weapon_ShootPosition() );
			victim->TakeDamage( damageInfo ); 

			trace_t trace;
			const float rayLength = 80.0f;
			Vector forward;
			EyeVectors( &forward );
			forward.NormalizeInPlace();
			forward.z -= 0.2f;
			UTIL_TraceLine( EyePosition(), EyePosition() + forward * rayLength, MASK_SHOT, this, COLLISION_GROUP_NONE, &trace );
			if ( trace.m_pEnt == victim )
			{
				CDisablePredictionFiltering sendToHunter;
				UTIL_BloodDecalTrace( &trace, BLOOD_COLOR_RED );

				// This puts some spray coming off of where the trace hit
				CEffectData	data;
				data.m_vOrigin = trace.endpos;
				data.m_vNormal = forward * -1;
				data.m_nEntIndex = trace.m_pEnt ?  trace.m_pEnt->entindex() : 0;
				data.m_flMagnitude = 20.0f;
				DispatchEffect( "csblood", data );
			}

			BloodyHands_Increment();

			QueueScreenBloodSplatter( 1, 0 ); // blood splatters for me
			victim->QueueScreenBloodSplatter( 1, 0 ); // blood splatters for him

			if ( !victim->IsAlive() )
			{
				BloodyHands_SetToMax();
				OnPounceEnded();
			}
		}	
	}
	}, this, victim );
}

int CTerrorPlayer::GetSurvivorSlot()
{
	int idx = -1;
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if (player == NULL)
			continue;

		if (FNullEnt( player->edict() ))
			continue;

		if (!player->IsPlayer())
			continue;

		if( !player->IsConnected() )
			continue;

		if( player->IsOnASurvivorTeam() )
			idx++;

		if( player == this )
			break;
	}
	return idx;
}

#define BLOODY_HANDS_MAX_LEVEL 10

void CTerrorPlayer::BloodyHands_Increment( void )
{
	m_iBloodyHandsLevel = clamp( m_iBloodyHandsLevel + 1, 0, BLOODY_HANDS_MAX_LEVEL );
}

void CTerrorPlayer::BloodyHands_SetToMax( void )
{
	m_iBloodyHandsLevel = BLOODY_HANDS_MAX_LEVEL;
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::QueuePummelVictim( CTerrorPlayer *pVictim, float flDelay )
{
	return Named::CTerrorPlayer_QueuePummelVictim.Invoke( [&]() -> void
	{
	m_queuedPummelVictim = pVictim;
	if ( pVictim )
	{
		pVictim->m_queuedPummelAttacker = this;
		AddFlag( FL_FROZEN );
	}

	if( flDelay == -1.0f )
	{
		// -1 means "after I'm done staggering from the impact"
		m_flQueuedPummelTime = -1.0f;
	}
	else
	{
		// Otherwise, just observe this time delay
		m_flQueuedPummelTime = gpGlobals->curtime + flDelay;
	}
	}, this, pVictim, flDelay );
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStartCarryingVictim( CTerrorPlayer *pVictim )
{
	return Named::CTerrorPlayer_OnStartCarryingVictim.Invoke( [&]() -> void
	{
	IGameEvent* event = gameeventmanager->CreateEvent( "charger_carry_start" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", pVictim->GetUserID() );
		gameeventmanager->FireEvent( event );
	}			

	m_carryVictim.Set( pVictim );
	pVictim->OnStartBeingCarried( this );

	// Shake our controller to let us know we've hit
	RumbleEffect( RUMBLE_L4D_CHARGER_CARRY, 0, RUMBLE_FLAG_RESTART );
	}, this, pVictim );
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStartBeingCarried( CTerrorPlayer *pAttacker )
{
	StopRevivingSomeone();
	StopBeingRevived();
	StopUseActions();
	StopBeingDragged();
	CancelStagger();
	CancelTug();

	if ( IsTongueVictim() )
	{
		GetTongueOwner()->ReleaseTongueVictim();
	}
	if ( IsPounceVictim() )
	{
		GetPounceAttacker()->OnPounceEnded();
	}
	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	pAttacker->m_fSpecialAttachTime = 0.2f;
	pAttacker->m_specialAttachTimer.Start( 0.2f );

	m_carryAttacker.Set( pAttacker );

	// Holster their weapon
	CTerrorWeapon *pWeapon = ToTerrorWeapon( GetActiveWeapon() );
	if ( pWeapon )
	{
		pWeapon->OnPouncedUpon();
		pWeapon->Holster( NULL );

		// If we holster a grenade we're throwing, it can go  away, so we need to holster the next weapon.
		CTerrorWeapon *pNextWeapon = ToTerrorWeapon( GetActiveWeapon() );
		if ( pNextWeapon && pNextWeapon != pWeapon )
		{
			pNextWeapon->Holster( NULL );
		}
	}

	DoAnimationEvent( PLAYERANIMEVENT_CHARGER_CARRYING_ME );

	// Impact them hard enough to cause a rumble
	RumbleEffect( RUMBLE_L4D_CHARGER_CARRY, 0, RUMBLE_FLAG_RESTART );
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnCarryEnded( bool bAllowRecursion, bool bDueToImpact, bool bDontAbortVictims )
{
	if( IsCarryAttacker() )
	{
		if( !bDueToImpact )
		{
			//We came to a normal stop at the end of a charge. So drop our survivor and eat them.
			QueuePummelVictim( GetCarryVictim() );
		}

		if( bAllowRecursion )
		{
			GetCarryVictim()->OnCarryEnded( false, bDueToImpact, bDontAbortVictims );
		}

		IGameEvent* event = gameeventmanager->CreateEvent( "charger_carry_end" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			if ( m_carryVictim.Get() )
			{
				event->SetInt( "victim", m_carryVictim.Get()->GetUserID() );
			}
			gameeventmanager->FireEvent( event );
		}			

		m_carryVictim.Set( NULL );
	}
	else if( IsCarryVictim() && !bDontAbortVictims )
	{
		m_bSpecialFirmAttach = false;
		SetParent( NULL );

		if( bAllowRecursion )
		{
			GetCarryAttacker()->OnCarryEnded( false, bDueToImpact, bDontAbortVictims );
		}

		m_carryAttacker.Set( NULL );
	}
}



//--------------------------------------------------------------------------------------------------------
// Set myself up, then notify the victim
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStartPummelingSurvivor( CTerrorPlayer *pVictim )
{
	pVictim->OnStartBeingPummeled( this );
	m_pummelVictim.Set( pVictim );

	IGameEvent* event = gameeventmanager->CreateEvent( "charger_pummel_start" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", pVictim->GetUserID() );
		gameeventmanager->FireEvent( event );
	}			
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStartBeingPummeled( CTerrorPlayer *pAttacker )
{
	StopRevivingSomeone();
	StopBeingRevived();
	OnPummelEnded();
	StopUseActions();
	StopBeingDragged();
	CancelStagger();
	CancelTug();

	// Pummeling breaks smoker tongue
	if ( IsTongueVictim() )
	{
		GetTongueOwner()->ReleaseTongueVictim();
	}

	// Pummeling breaks pouncing
	if ( IsPounceVictim() )
	{
		GetPounceAttacker()->OnPounceEnded();
	}

	// Pummeling breaks jockey
	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	AI_CriteriaSet pounceSpeakCriteria( "subject", SurvivorCharacterName( GetCharacter() ) );
	g_ResponseQueueManager.GetQueue()->Add( "SurvivorWasCharged", &pounceSpeakCriteria, 0.0f, kDRT_ANY, this );

	m_pummelAttacker.Set( pAttacker );

	ElectHeroicSurvivorBot();

	GetMusic()->OnPummeled();
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPummelEnded( bool bAllowRecursion, CTerrorPlayer *pRescuer )
{
	if( IsPummeling() )
	{
		RemoveFlag( FL_FROZEN );

		if( bAllowRecursion )
		{
			GetPummelVictim()->OnPummelEnded( false );
		}

		IGameEvent* event = gameeventmanager->CreateEvent( "charger_pummel_end" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "victim", GetPummelVictim()->GetUserID() );
			event->SetInt( "rescuer", pRescuer ? pRescuer->GetUserID() : 0 );
			gameeventmanager->FireEvent( event );
		}			

		m_pummelVictim.Set( NULL );
		m_queuedPummelVictim.Set( NULL );

		CCharge *pCharge = dynamic_cast< CCharge * >(GetCustomAbility());

		if ( pCharge )
		{
			pCharge->ResetChargeTimer();
		}
	}
	else if( IsPummelVictim() )
	{
		// Prevent friendly fire in the case someone overkilled the charger attacking me.
		m_invulnerabilityTimer.Start( 2.0f );

		if( bAllowRecursion )
		{
			GetPummelAttacker()->OnPummelEnded( false );
		}

		SetParent( NULL );
		SetMoveType ( MOVETYPE_WALK );

		m_pummelAttacker.Set( NULL );
		m_queuedPummelAttacker.Set( NULL );
		GetMusic()->OnPummeledEnd();

		// Just make sure we are not stuck.
		WarpToValidPositionIfStuck();
	}
}

//--------------------------------------------------------------------------------------------------------
// we, a survivor, were pounced upon.
// SEE ALSO: OnPouncedOnSurvivor, which is the function that calls this one.
// Some work on my members is still done by the pouncer, rather than the pouncee.
//
void CTerrorPlayer::OnPouncedUpon( CTerrorPlayer * RESTRICT pPouncer )
{
	if ( m_survivorCharacter >= 0 && m_survivorCharacter < NUM_SURVIVOR_CHARACTERS )
	{
		++m_currentStats[ m_survivorCharacter ].pounces;
	}

	m_pounceAttacker = pPouncer;
	m_pounceDurationTimer.Start();
	CTerrorWeapon *weapon = assert_cast< CTerrorWeapon * >( GetActiveCSWeapon() );
	if ( weapon )
	{
		weapon->OnPouncedUpon();
		weapon->Holster( NULL );

		// If we holster a grenade we're throwing, it can go  away, so we need to holster the next weapon.
		CTerrorWeapon *nextWeapon = assert_cast< CTerrorWeapon * >( GetActiveCSWeapon() );
		if ( nextWeapon && nextWeapon != weapon )
		{
			nextWeapon->Holster( NULL );
		}
	}

	// Pouncing breaks out the jockey and smoker
	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	if ( IsTongueVictim() )
	{
		GetTongueOwner()->ReleaseTongueVictim();
	}

	if( GetCarryAttacker() )
	{
		GetCarryAttacker()->OnCarryEnded( true, false );
	}

	if( IsPummelVictim() )
	{
		GetPummelAttacker()->OnPummelEnded( true );
	}

	StopRevivingSomeone();
	StopBeingRevived();
	StopUseActions();
	StopBeingDragged();
	GetMusic()->OnPounced();
	CancelStagger();
	CancelTug();

	pPouncer->DoAnimationEvent( PLAYERANIMEVENT_HUNTER_POUNCING );
	DoAnimationEvent( PLAYERANIMEVENT_POUNCEDON );

	AI_CriteriaSet pounceSpeakCriteria( "subject", SurvivorCharacterName( GetCharacter() ) );
	g_ResponseQueueManager.GetQueue()->Add( "SurvivorWasPounced", &pounceSpeakCriteria, 0.0f, kDRT_ANY, this );

	ElectHeroicSurvivorBot();

	// Rumble their controller
	RumbleEffect( RUMBLE_L4D_PLAYER_POUNCED, 0, RUMBLE_FLAG_RESTART );
}

ConVar z_jockey_leapton_surv_bark( "z_jockey_pounced_surv_bark", "1", FCVAR_CHEAT, "Select between behaviors for survivor shouts when pounced by jockey. 0 dispatches a SurvivorJockeyed concept to all players via THEN_ANY, 1 dispatches SurvivorJockeyed only to the pounced player and SurvivorJockeyedOther to all other players." );

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeptOnSurvivor( CTerrorPlayer *pVictim )
{
	return Named::CTerrorPlayer_OnLeptOnSurvivor.Invoke( [&]() -> void
	{
	if ( SurvivorNoPounceOrTongue.GetBool() ||( IsInCommentaryMode() && !pVictim->IsBot() ) )
		return;

	// Don't allow riding if survivor is pounced or pounded
	if ( pVictim->IsPounceVictim() || pVictim->IsPummelVictim() )
	{
		return;
	}

	if ( pVictim && pVictim->IsShoving() )
	{
		if ( pVictim->IsLookingTowards( this, cos( DEG2RAD( versus_shove_jockey_fov_leaping.GetFloat() * 0.5f ) ) ) )
		{
			Vector dir = GetAbsOrigin() - pVictim->GetAbsOrigin();
			dir.NormalizeInPlace();

			OnShovedBySurvivor( pVictim, dir );
			return;
		}
	}

	// End the ride for any jockey currently on this victim
	if ( pVictim->IsJockeyVictim() )
	{
		// If we're already mounted on this victim, bail
		if ( pVictim->GetJockeyAttacker() == this )
			return;

		pVictim->GetJockeyAttacker()->OnRideEnded();
	}

	// Let the jockey cause damage right away
	m_rideDamageTimer.Start( 0.f );

	SetJockeyVictim( pVictim );
	SetJockeyAttacker( NULL );

	pVictim->SetJockeyVictim( NULL );
	pVictim->SetJockeyAttacker( this );

	// huge duration, we'll reset when finished
	Vocalize("JockeyZombie.Ride", -1);

	// Holster their weapon
	CTerrorWeapon *pTheirWeapon = ToTerrorWeapon( pVictim->GetActiveWeapon() );
	if ( pTheirWeapon )
	{
		pTheirWeapon->OnPouncedUpon();
		pTheirWeapon->Holster( NULL );

		// If we holster a grenade we're throwing, it can go  away, so we need to holster the next weapon.
		CTerrorWeapon *pNextWeapon = ToTerrorWeapon( pVictim->GetActiveWeapon() );
		if ( pNextWeapon && pNextWeapon != pTheirWeapon )
		{
			pNextWeapon->Holster( NULL );
		}
	}

	// Leaping on breaks smoker tongue
	if ( pVictim->IsTongueVictim() )
	{
		pVictim->GetTongueOwner()->ReleaseTongueVictim();
	}

	pVictim->StopRevivingSomeone();
	pVictim->StopBeingRevived();
	pVictim->StopUseActions();
	pVictim->ClearUseEntity();
	pVictim->SetPushEntity( NULL );
	if ( pVictim->GetActiveTerrorWeapon() )
	{
		pVictim->GetActiveTerrorWeapon()->SuppressHelpingHands();
	}
	pVictim->StopBeingDragged();
	pVictim->GetMusic()->OnJockeyRide();
	pVictim->CancelStagger();
	pVictim->CancelTug();
	pVictim->ElectHeroicSurvivorBot();

	SetModelScale( GetCharacterScale( pVictim->GetCharacter() ) );

	EmitSound( "Zombie.Punch" );

	PounceStumbleNearbySurvivors stumble( this, pVictim );
	ForEachSurvivor( stumble );

	m_jockeyStaggerValues.z = 0.0f; // reinitialize the control amount to neutral

	// dispatch into response system.
	AI_CriteriaSet jockeySpeakCriteria( "subject", SurvivorCharacterName( pVictim->GetCharacter() ) );
	if ( z_jockey_leapton_surv_bark.GetInt() == 0 )
	{
		// dispatch a THEN_ANY to all players. The "who" will be the player dispatched to and "subject" the character pounced.
		g_ResponseQueueManager.GetQueue()->Add( "SurvivorJockeyed", &jockeySpeakCriteria, 0.0f, kDRT_ANY, this );
	}
	else
	{
		// the pounced survivor gets a "SurvivorJockeyed" concept
		QueueSpeak( "SurvivorJockeyed", pVictim, 0, jockeySpeakCriteria );
		// everyone else gets "SurvivorJockeyedOther"
		g_ResponseQueueManager.GetQueue()->Add( "SurvivorJockeyedOther", &jockeySpeakCriteria, 0.0f, kDRT_ANY, pVictim );

	}

	GetPlayerAnimState()->DoAnimationEvent( PLAYERANIMEVENT_JOCKEY_RIDING );
	pVictim->GetPlayerAnimState()->DoAnimationEvent( PLAYERANIMEVENT_RIDDEN );

	m_fSpecialAttachTime = 0.4f;
	m_specialAttachTimer.Start( 0.4f );

	SetRideStartTime( gpGlobals->curtime );
	IGameEvent *event = gameeventmanager->CreateEvent( "jockey_ride" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", pVictim->GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	// Start a rumble for the victim we're riding
	pVictim->RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );
	pVictim->RumbleEffect( RUMBLE_L4D_JOCKEY_RIDE, 0, RUMBLE_FLAG_LOOP );

	// Start a rumble for us
	RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );
	RumbleEffect( RUMBLE_L4D_JOCKEY_RIDE, 0, RUMBLE_FLAG_LOOP );
	}, this, pVictim );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnRideEnded( CTerrorPlayer *rescuer )
{
	StopSound("JockeyZombie.Ride");
	m_vocalizeTimer.Start( 0.0 );

	CTerrorPlayer *pRideVictim = GetJockeyVictim();
	if ( pRideVictim )
	{
		DoAnimationEvent( PLAYERANIMEVENT_ATTACK_CANCEL );

		pRideVictim->GetMusic()->OnJockeyRideEnded();

		AI_CriteriaSet jockeySpeakCriteria( "subject", SurvivorCharacterName( pRideVictim->GetCharacter() ) );
		g_ResponseQueueManager.GetQueue()->Add( "SurvivorJockeyEnded", &jockeySpeakCriteria, 0.0f, 
			CResponseQueue::CFollowupTargetSpec_t(pRideVictim), NULL );

		// Set the leap ability timer to its proper value for dismounting
		CLeap *pLeap = dynamic_cast< CLeap * >( GetCustomAbility() );
		if ( pLeap )	
		{
			pLeap->StartActivationTimer( ZombieLeapIntervalPostRide.GetFloat() );
		}

		int iRideSeconds = (int)( gpGlobals->curtime - m_flRideStartTime );
		CheckForLongestJockeyRide( iRideSeconds );

		// Send the game event
		IGameEvent *pEvent = gameeventmanager->CreateEvent( "jockey_ride_end" );
		if ( pEvent )
		{
			pEvent->SetInt( "userid", GetUserID() );
			if ( pRideVictim )
			{
				pEvent->SetFloat( "ride_length", gpGlobals->curtime - m_flRideStartTime );
				pEvent->SetInt( "victim", pRideVictim->GetUserID() );
				pEvent->SetInt( "rescuer", rescuer ? rescuer->GetUserID() : 0 );
			}
			else
			{
				pEvent->SetInt( "ride_length", 0 );
			}

			gameeventmanager->FireEvent( pEvent );
		}

		pRideVictim->SetJockeyAttacker( NULL );
		SetJockeyVictim( NULL );

		SetParent( NULL );
		SetMoveType ( MOVETYPE_WALK );

		SetModelScale( 1.0f );

		// Make them invulnerable for a couple seconds so you don't FF them when you were shooting at the jockey
		pRideVictim->m_invulnerabilityTimer.Start( 2.0f );

		// Re-enable their weapon
		CWeaponCSBase *pTheirWeapon = pRideVictim->GetActiveCSWeapon();
		if ( pTheirWeapon )
		{
			pTheirWeapon->Deploy();
		}

		// Show that our weapon is active again
		CTerrorWeapon *pOurWeapon = GetActiveTerrorWeapon();
		if ( pOurWeapon )
		{
			pOurWeapon->SendWeaponAnim( ACT_VM_DEPLOY );
		}

		m_specialAttachTimer.Invalidate();

		// Start a rumble for the victim we're riding and for us
		pRideVictim->RumbleEffect( RUMBLE_L4D_JOCKEY_RIDE, 0, RUMBLE_FLAG_STOP );
		RumbleEffect( RUMBLE_L4D_JOCKEY_RIDE, 0, RUMBLE_FLAG_STOP );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPounceEnded( void )
{
	if ( m_isAttemptingToPounce )
	{
		if ( IsStunned() )
		{
			EmitSound( "HunterZombie.Pounce.Cancel" );
		}
	}

	if ( m_isPouncedOnVictim )
	{
		m_pounceAttackCancelFrame = gpGlobals->framecount;
	}

	CTerrorPlayer *victim = GetPounceVictim();
	if ( victim )
	{
		DoAnimationEvent( PLAYERANIMEVENT_ATTACK_CANCEL );

		victim->GetMusic()->OnPounceEnded();
		victim->m_pounceAttacker.Set( NULL );

		CWeaponCSBase *weapon = victim->GetActiveCSWeapon();
		if ( weapon )
		{
			weapon->Deploy();
		}

		const float PounceInvulnerabilityDuration = 2.0f;
		victim->m_invulnerabilityTimer.Start( PounceInvulnerabilityDuration );

		// Force the victim into completely crouched state, so he can stand up afterward.
		// TODO: find out why this bandaid is necessary.  Without it survivors who are
		// saved from pounces sometimes end up at full run speed with crouch eyeheight
		// and crouch anims.
		victim->m_Local.m_bDucked = true;		// we're fully crouched
		victim->m_Local.m_bDucking = false;		// we're not currently crouching or uncrouching
		victim->m_Local.m_nDuckTimeMsecs = 0;	// clear timestamp used for viewheight adjustment while crouching/uncrouching
		victim->AddFlag( FL_DUCKING );			// add the "fully crouched" flag
	}

	IGameEvent *event = gameeventmanager->CreateEvent( "pounce_end" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		if ( victim )
		{
			event->SetInt( "victim", victim->GetUserID() );
		}

		gameeventmanager->FireEvent( event );
	}

	m_pounceVictim.Set( NULL );
	m_pounceAttacker.Set( NULL );
	m_isAttemptingToPounce = false;

	if ( m_isPouncedOnVictim )
	{
		CTerrorWeapon *weapon = assert_cast< CTerrorWeapon * >( GetActiveCSWeapon() );
		if ( weapon )
		{
			weapon->SendWeaponAnim( ACT_VM_DEPLOY );
		}
	}
	m_isPouncedOnVictim = false;

	// interrupt the lunge ability
	CBaseAbility *lunge = GetCustomAbility();
	if ( lunge )
	{
		lunge->OnStunned( 0.0f );	// cancels lunge
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::GrabVictimWithTongue( CTerrorPlayer *victim )
{
	return Named::CTerrorPlayer_GrabVictimWithTongue.Invoke( [&]() -> void
	{
	if ( SurvivorNoPounceOrTongue.GetBool() || (IsInCommentaryMode() && !victim->IsBot()) )
	{
		ReleaseTongueVictim();
		return;
	}

	if( victim == NULL || victim->GetTongueOwner() != NULL )
	{
		ReleaseTongueVictim();
		return;
	}

	// Don't allow tonguing of pounced or pummeled survivors
	if ( victim->IsPounceVictim() || victim->IsPummelVictim() )
	{
		ReleaseTongueVictim();
		return;
	}

	if ( victim->IsJockeyVictim() )
	{
		victim->GetJockeyAttacker()->OnRideEnded();
	}

	OnGrabbingWithTongue(victim);
	victim->OnGrabbedByTongue(this);

	IGameEvent *event = gameeventmanager->CreateEvent( "tongue_grab" );
	if( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", victim->GetUserID() );
		gameeventmanager->FireEvent( event );
		//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: tongue_grab\n", gpGlobals->curtime );
	}

	AbilityDebug( victim, "Tongue grab starting." );

	// Rumble the controller so we know we connected
	RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );
	}, this, victim );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ReleaseTongueVictim( bool forceEvent )
{
	CTerrorPlayer *pTongueVictim = GetTongueVictim();

	if ( !pTongueVictim && !forceEvent )
		return;

	CTongue *pTongue = dynamic_cast< CTongue * >(GetCustomAbility());

	if ( pTongue && pTongueVictim )
	{
		pTongue->ResetTongueTimer();
	}
	
	IGameEvent *event = gameeventmanager->CreateEvent( "tongue_release" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "victim", pTongueVictim ? pTongueVictim->GetUserID() : 0 );

		if ( pTongue && pTongueVictim )
		{
			Vector vPullLength = pTongue->GetVictimOriginalPosition() - pTongueVictim->GetAbsOrigin();
			event->SetInt( "distance", vPullLength.Length() );
		}
		else
		{
			event->SetInt( "distance", 0 );
		}

		gameeventmanager->FireEvent( event );
	}

	if ( pTongueVictim )
	{
		m_tongueVictim.Get()->OnReleasedByTongue();
	}

	OnReleasingWithTongue();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHurtBySpit()
{
	if( gpGlobals->curtime - GetTimeLastHurtBySpit() > 1.0f )
	{
		// Haven't been hurt by spit in a while, so this is a new 'instance' of entering
		// spit. Trigger the event that helps the AI move out of the spit.
		if( IsBot() )
		{
			MyNextBotPointer()->OnEnteredSpit();
		}

		// Game event.
		IGameEvent *event = gameeventmanager->CreateEvent( "entered_spit" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		GetMusic()->OnSpitterSpitAttack();

		SpeakIfAllowed( "GooedBySpitter", SPEECH_PRIORITY_NORMAL );
	}

	m_flTimeLastHurtBySpit = gpGlobals->curtime;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetNoiseLevel( void ) const
{
	// calculate our decayed noise level
	float level = m_noiseLevel;
	if (level > 0.0f)
	{
		float holdTime = ZombieNoiseLevelHoldTime.GetFloat();
		float totalTime = gpGlobals->curtime - m_noiseLevelTime;
		if ( totalTime > holdTime )
		{
			float decayTime = totalTime - holdTime;
			level -= decayTime * ZombieNoiseLevelFadeRate.GetFloat();
			level = clamp( level, 0.0f, level );
		}
	}

	return level;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CreateNoise( float noiseLevel )
{
	return Named::CTerrorPlayer_CreateNoise.Invoke( [&]() -> void
	{
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		return;

	if ( GetTeamNumber() != TEAM_SURVIVOR )	// optimization - zombies don't glow - neither should l4d1 survivors
		return;

	float flMaxNoiseLevel = ZombieNoiseLevelMax.GetFloat();
	noiseLevel = MIN( noiseLevel, flMaxNoiseLevel );	// Clamp noises to the max brightness

	float currentNoiseLevel = GetNoiseLevel();
	if ( noiseLevel < currentNoiseLevel )
		return; // We don't care about a burp when we are firing a machine gun

	m_noiseLevelTime = gpGlobals->curtime;
	m_noiseLevel = noiseLevel;
	m_noiseLevelLatch = ( ( m_noiseLevelLatch + 1 ) % ( 1 << kTerrorNoiseLevelLatchBits ) );
	}, this, noiseLevel );
}



//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	return Named::CBaseEntity_TestHitboxes.Invoke( [&]() -> bool
	{
	CStudioHdr *pStudioHdr = GetModelPtr( );
	if (!pStudioHdr)
	{
		Assert(!"CCSPlayer::TestHitboxes: model missing");
		return false;
	}

	mstudiohitboxset_t *set = pStudioHdr->pHitboxSet( m_nHitboxSet );
	if ( !set || !set->numhitboxes )
		return false;

	CBoneCache *pcache = GetBoneCache( );

	matrix3x4_t *hitboxbones[MAXSTUDIOBONES];
	pcache->ReadCachedBonePointers( hitboxbones, pStudioHdr->numbones() );

	// Sorted list of hitgroups, from high damage to low
	CUtlVector< int > sortedHitgroups;
	sortedHitgroups.AddToTail( HITGROUP_HEAD );		// Start with the head
	sortedHitgroups.AddToTail( HITGROUP_STOMACH );	// Stomach has an increased multiplier also
	sortedHitgroups.AddToTail( HITGROUP_CHEST );
	sortedHitgroups.AddToTail( HITGROUP_RIGHTARM );
	sortedHitgroups.AddToTail( HITGROUP_LEFTARM );
	sortedHitgroups.AddToTail( HITGROUP_GENERIC );
	sortedHitgroups.AddToTail( HITGROUP_RIGHTLEG );	// Legs have a low multiplier
	sortedHitgroups.AddToTail( HITGROUP_LEFTLEG );	// Legs have a low multiplier

	TraceToStudioGrouped( physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, tr, sortedHitgroups );

	return true;
	}, this, ray, fContentsMask, tr );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::PickupObject( CBaseEntity *pObject, bool bLimitMassAndSize )
{
	// PZs can't carry objects
	if ( !IsOnASurvivorTeam() )
		return;

	SetLastUsedEntity( pObject );

	// if this is a gas can, pick it up and convert it to a fake gas can weapon so carrying looks better
	if ( FStrEq( pObject->GetClassname(), "prop_physics" ) )
	{
		const char *propName = pObject->GetModelName().ToCStr();

		for ( int i=0; i<WEAPON_MAX; ++i )
		{
			CTerrorWeaponInfo *info = CTerrorWeaponInfo::GetWeaponInfo( (CSWeaponID)i );
			if ( !info )
				continue;

			if ( FStrEq( info->szWorldModel, propName ) )
			{
				// give us a carried prop weapon
				const char *className = info->szClassName;
				if ( GiveNamedItem( className, 0, true, pObject ) )
				{
					// delete the phys object we were picking up
					UTIL_Remove( pObject );
				}
				return;
			}
		}
	}

	if ( TheDirector->GetChallengeMode()->CanPickupObject( this, pObject ) )
	{
		// can't pick up what you're standing on
		if ( GetGroundEntity() == pObject )
			return;

		// can't pick things up in the air
		if ( !GetGroundEntity() )
			return;

		if ( bLimitMassAndSize == true )
		{
			const float MassLimit = 35.0f;
			const float SizeLimit = 128.0f;
			if ( CanPickupObject( pObject, MassLimit, SizeLimit ) == false )
				return;
		}

		// Can't be picked up if NPCs are on me
		if ( pObject->HasNPCsOnIt() )
			return;

		// don't pick up weapons
		if ( dynamic_cast< CWeaponCSBase * >(pObject) )
			return;

		PlayerPickupObject( this, pObject );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsHoldingEntity( CBaseEntity *pEnt )
{
	return PlayerPickupControllerIsHoldingEntity( m_hUseEntity, pEnt );
}

CBaseEntity * CTerrorPlayer::GetHeldEntity( void )
{
	CBaseEntity *pHeld = PlayerPickupWhatIsHeld( m_hUseEntity );
	return pHeld;
}

//--------------------------------------------------------------------------------------------------------
//TODO: make this MP fixup work across mods
CBasePlayer * CBasePlayer::PlayerHoldingEntity( CBaseEntity *pEnt )
{
	CBasePlayer *pPlayer = NULL;
	if ( gpGlobals->maxClients > 1 )
	{
		for ( int i=0; i<gpGlobals->maxClients; ++i )
		{
			pPlayer = UTIL_PlayerByIndex( i + 1 );
			if ( pPlayer )
			{
				if ( pPlayer->IsHoldingEntity( pEnt ) )
				{
					return pPlayer;
				}
			}
		}
	}
	else
	{
		return UTIL_GetLocalPlayer();
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetHeldObjectMass( IPhysicsObject *pHeldObject )
{
	float mass = PlayerPickupGetHeldObjectMass( m_hUseEntity, pHeldObject );
	return mass;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ForceDropOfCarriedPhysObjects( CBaseEntity *pOnlyIfHoldingThis )
{
	// Drop any objects being handheld.
	ClearUseEntity();
	SetPushEntity( NULL );
}


//--------------------------------------------------------------------------------------------------------
/**
 * This player zombie will be culled after a few seconds warning
 */
void CTerrorPlayer::StartRangeCull( void )
{
	if ( IsA( ZOMBIE_TANK ) )
		return;

	if ( !m_isCulling )
	{
		m_isCulling = true;
		m_isRelocating = false;
		if ( IsA( ZOMBIE_TANK ) )
		{
			m_cullTimer.Start( ZombieCullTimeout.GetFloat() );
		}
		else
		{
			if ( IsBot() )
			{
				m_isRelocating = true;
				m_cullTimer.Start( 0.5f ); // auto-cull bots
			}
			else
			{
				m_cullTimer.Invalidate();
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Player no longer needs to be culled
 */
void CTerrorPlayer::CancelRangeCull( void )
{
	m_isCulling = false;
	m_isRelocating = false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Player becomes stunned for a duration
 */
void CTerrorPlayer::OnStunned( float duration )
{
	// If we were falling into the survivors, and one shoved us before we hit the ground, don't splat when you land.
	if ( IsA( ZOMBIE_BOOMER ) )
	{
		m_Local.m_flFallVelocity = 0.0f;
	}

	if ( m_stunImmunityTimer.IsElapsed() )
	{
		m_stunTimer.Start( duration );

		CBaseAbility *ability = GetCustomAbility();
		if ( ability )
		{
			ability->OnStunned( duration );
		}

		CTerrorWeapon *activeWeapon = assert_cast<CTerrorWeapon *> (GetActiveWeapon());
		if ( activeWeapon )
			activeWeapon->OnStunned( duration );
	}

	// each stun attempt restarts the immunity timer
	m_stunImmunityTimer.Start( SurvivorStunImmunityDuration.GetFloat() );

	OnPounceEnded();
	if ( GetTongueVictim() )
		GetTongueVictim()->AbilityDebug( GetTongueVictim(), "Tongue letting go on getting bashed." );
	ReleaseTongueVictim();
	OnRideEnded();

	// Big rumble to knock us around
	RumbleEffect( RUMBLE_L4D_STINGER_LARGE, 0, RUMBLE_FLAG_RESTART );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Queue a force to be shoved by during our next gamemovement
 */
void CTerrorPlayer::SetShoveForce( const Vector& force )
{
	m_shoveForce = force;
}



//--------------------------------------------------------------------------------------------------------
/**
 * Called when the player is falling
 */
void CTerrorPlayer::OnFalling( void )
{
	return Named::CTerrorPlayer_OnFalling.Invoke( [&]() -> void
	{
	if ( GetTeamNumber() != TEAM_SURVIVOR )
		return;

	// Don't yell if we're not going to take falling damage
	if ( SuppressFallingDamage() )
		return;

	if ( m_vocalizeTimer.IsElapsed() )
	{
		if ( GetViewEntity() == NULL || GetViewEntity() == this )
		{
			float estimatedDamage = EstimateFallingDamage();
			if ( estimatedDamage > SurvivorIncapacitatedMaxFallDamage.GetFloat() )
			{
				// we're falling to our death - search for cameras to look through
				CBaseEntity *camera = gEntList.FindEntityByClassnameNearestFast( pointDeathfallCameraStr, GetAbsOrigin(), 10000 );
				if ( camera && ComputeLOS( camera->GetAbsOrigin(), GetAbsOrigin() ) )
				{
					variant_t emptyVariant;
					camera->AcceptInput( "Enable", this, NULL, emptyVariant, 0 );
				}
			}
		}

		ClearUseEntity(); // drop what we're carrying
		SetPushEntity( NULL );

		bool trackFallSound = true;
		const char *fallSound = "Player.Fall";

		if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			if ( GetClass() == ZOMBIE_HUNTER )
			{
				fallSound = "PlayerZombie.Fall";
				trackFallSound = false;
			}
			else
			{
				return;
			}
		}
		else
		{
			// survivors shouldn't yell when falling into water
			trace_t trace;
			const Vector& start = GetAbsOrigin();
			Vector end( start.x, start.y, start.z - 1000 );
			UTIL_TraceEntity( this, start, end, PlayerSolidMask(), this, COLLISION_GROUP_NONE, &trace );
			if ( trace.fraction > 0.0f && trace.fraction < 1.0f )
			{
				end.z = trace.endpos.z + 1.0f;
				if ( enginetrace->GetPointContents( end, MASK_WATER ) & MASK_WATER )
				{
					return;
				}
			}
		}

		CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
		if ( trackFallSound )
		{
			const float duration = 5.0f;
			EmitTrackedSound( fallSound, duration );
		}
		else
		{
			EmitSound( fallSound );
		}
		m_vocalizeTimer.Start( 1.5f );
	}
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnGroundChanged( CBaseEntity *oldGround, CBaseEntity *newGround )
{
	if ( oldGround == NULL && newGround != NULL )
	{
		StopTrackedSound( "Player.Fall" );
		if ( IsA( ZOMBIE_HUNTER ) && IsDucked() )
		{
			CBaseAbility *ability = GetCustomAbility();
			if ( ability )
				ability->OnCrouchStart();
		}
	}

	if ( newGround != NULL )
	{
		CBaseEntity *viewEntity = GetViewEntity();
		if ( IsAlive() && m_Local.m_flFallVelocity < PLAYER_FATAL_FALL_SPEED &&
			viewEntity != this && viewEntity != NULL && viewEntity->ClassMatches( "point_deathfall_camera" ) )
		{
			ClearZoomOwner();
			SetFOV( this, 0 );
			SetViewEntity( NULL );
		}

		// Survivors standing on cars can trigger car alarms
		if ( IsOnASurvivorTeam() )
		{
			if ( newGround->ClassMatches( "prop_car_alarm" ) )
			{
				variant_t emptyVariant;
				newGround->AcceptInput( "SurvivorStandingOnCar", this, this, emptyVariant, 0 );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
// If I'm standing on an elevator or a func_track_train, this function will return it. Otherwise you'll
// get NULL. Not a great name, I know. 
//--------------------------------------------------------------------------------------------------------
CBaseEntity *CTerrorPlayer::GetMovingPlatform()
{
	CBaseEntity *pGroundEnt = GetGroundEntity();

	if( pGroundEnt == NULL || pGroundEnt->IsWorld() )
	{
		// A couple of fast and easy early-outs with no casting. 
		// Easily the majority cases (sjb)
		return NULL;
	}

	CFuncElevator *pFuncElevator = dynamic_cast< CFuncElevator * >( pGroundEnt );
	if( pFuncElevator != NULL )
	{
		return pFuncElevator;
	}

	CFuncTrackTrain *pFuncTrackTrain = dynamic_cast< CFuncTrackTrain * >( pGroundEnt );
	{
		return pFuncTrackTrain;
	}

	// We don't acknowledge this to be a type of moving platform.
	return NULL;
}
//--------------------------------------------------------------------------------------------------------
// Returns TRUE if I'm on a platform and that platform is moving. False if I'm not on a platform or 
// I am on a platform that is not moving.
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsOnMovingPlatformInMotion()
{
	CBaseEntity *pPlatform = GetMovingPlatform();

	if( !pPlatform )
	{
		return false;
	}

	return (pPlatform->GetAbsVelocity().LengthSqr() > 0.0f);
}

//--------------------------------------------------------------------------------------------------------
/**
 * Called when the player starts reloading
 */
void CTerrorPlayer::OnReloadStart( bool singleShell, int startingAmmo, bool partialReload )
{
	IGameEvent * event = gameeventmanager->CreateEvent( "weapon_reload" );
	if( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetBool( "manual", ( m_nButtons & IN_RELOAD ) ? true : false );
		gameeventmanager->FireEvent( event );
	}

	if ( IsSneaking() )
	{
		return;
	}

	if ( partialReload )
	{
		return;
	}

	if ( m_reloadVocalized )
	{
		// We already said "Reloading" this reload
		if ( ZombieReloadChatterDebug.GetBool() )
			DevMsg("No reload voice because: we already said Reloading and haven't finished.\n");

		return;
	}

	if ( !m_vocalizeTimer.IsElapsed() )
	{
		// We aren't allowed to talk yet
		if ( ZombieReloadChatterDebug.GetBool() )
			DevMsg("No reload voice because: VocalizeTimer still running.\n");

		return;
	}

	// Padding - don't say Reloading for a few seconds after saying something else
	const float ReloadingDelay = 3.0f;
	if ( m_vocalizeTimer.GetRemainingTime() > -ReloadingDelay )
	{
		return;
	}

	if ( singleShell && !m_reloadSoundTimer.IsElapsed() )
	{
		// We don't want to call out the reload of each of 7 shells
		if ( ZombieReloadChatterDebug.GetBool() )
			DevMsg("No reload voice because: Second or later shotgun shell.\n");

		return;
	}

	if ( singleShell && startingAmmo > ZombieReloadChatterShotgunAmmoThreshold.GetInt() )
	{
		// We are just topping off our shotgun and can still fight
		if ( ZombieReloadChatterDebug.GetBool() )
			DevMsg("No reload voice because: Topping off a shotgun.\n");

		return;
	}

	if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		LivePlayerCounter livingSurvivors( TEAM_SURVIVOR );
		ForEachPlayer( livingSurvivors );
		if ( livingSurvivors.GetCount() == 1 )
		{
			// We are the only person alive
			if ( ZombieReloadChatterDebug.GetBool() )
				DevMsg("No reload voice because: Everyone else is dead.\n");

			return;
		}
	}	

	bool definitelyVocalize = false;
	if ( GetIntensity()->GetCurrent() >= ZombieReloadChatterIntensity.GetFloat() )
	{
		// If we are really amped up, then we will say it in spite of the less important factors
		definitelyVocalize = true;
	}

	if ( !definitelyVocalize && HasEverSeenThreat() && GetTimeSinceThreatSeen() > ZombieReloadChatterRecentEnemy.GetFloat() )
	{
		// No baddies around for a while, and aren't really wound up
		if ( ZombieReloadChatterDebug.GetBool() )
			DevMsg("No reload voice because: Haven't seen a zombie recently.\n");

		return;
	}

	if ( !definitelyVocalize )
	{
		int nearbyFriends = GetNearbyFriendCount(ZombieReloadChatterNearbyFriendRange.GetFloat());
		if ( nearbyFriends == 0 )
		{
			// Friends are alive, but not nearby, so we only say it if we are too hyped to notice they aren't near
			if ( ZombieReloadChatterDebug.GetBool() )
				DevMsg("No reload voice because: Nobody nearby to hear.\n");

			return;
		}
	}

	if ( ZombieReloadChatterDebug.GetBool() )
	{
		if ( definitelyVocalize )
			DevMsg("YES reload voice because: Personal Intensity high enough to demand it.\n");
		else
			DevMsg("YES reload voice because: No reason not to.\n");
	}

	// We made it through the function!  Go ahead and say "Reloading!"
	m_reloadVocalized = true;
	CreateNoise(ZombieNoiseLevelVocalize.GetFloat());
	SpeakIfAllowed( "PlayerReloading", SPEECH_PRIORITY_LOW );
	m_vocalizeTimer.Start( 2.0f );

	if ( singleShell )
	{
		m_reloadSoundTimer.Start( ZombieReloadChatterShotgunInterval.GetFloat() );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnReloadEnd( void )
{
	m_reloadVocalized = false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnReloadAbort( void )
{
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetNearbyFriendCount( float range, bool checkLOS )
{
	int runningTotal = 0;

	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !player )
			continue;

		// ignore self
		if ( player->entindex() == entindex() )
			continue;

		// is it alive?
		if ( !player->IsAlive() )
			continue;

		// is it an enemy?
		if ( !player->InSameTeam( this ) )
			continue;

		Vector betweenUs = player->GetAbsOrigin() - GetAbsOrigin();
		if ( betweenUs.Length() < range )
		{
			// use cheaper position LOS check
			if ( !checkLOS || IsAbleToSee( player, DISREGARD_FOV ) )
			{
				++runningTotal;
			}
		}
	}
    return runningTotal;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetNearbyEnemyPlayerCount( float range, bool checkLOS, bool *anyFlashlights )
{
	int runningTotal = 0;
	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !player )
			continue;

		// ignore self
		if (player->entindex() == entindex())
			continue;

		// is it alive?
		if (!player->IsAlive())
			continue;

		// is it a real player
		if ( player->IsObserver() )
			continue;

		// is it an enemy?
		if (!player->InSameTeam( this ))
		{
			Vector betweenUs = player->GetAbsOrigin() - GetAbsOrigin();
			if ( betweenUs.Length() < range )
			{
				if (checkLOS)
				{
					trace_t tr;
					CTraceFilterNoNPCsOrPlayer traceFilter( this, COLLISION_GROUP_NONE );
					UTIL_TraceLine(EyePosition(), player->EyePosition(), MASK_L4D_VISION, &traceFilter, &tr);
					if ( tr.fraction < 1.0f && tr.m_pEnt != player )
						continue;
				}

				runningTotal++;
				if ( anyFlashlights && player->FlashlightIsOn() )
					*anyFlashlights = true;
			}
		}
	}
	return runningTotal;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Called when the player lands after a fall
 */
void CTerrorPlayer::OnFallDamage( float fallDamage )
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( IsA( ZOMBIE_BOOMER ) && ZombieExplodingSplat.GetFloat() > 0.0f && fallDamage > ZombieExplodingSplat.GetFloat() && !IsGhost() && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		trace_t trace;
		memset( &trace, 0, sizeof( trace_t ) );
		
		CTakeDamageInfo damageInfo( this, this, 100.0f, DMG_FALL );
		Vector dir( GetAbsVelocity() );
		if ( dir.IsZero() )
		{
			dir.z = -1;
		}
		dir.NormalizeInPlace();
		CalculateMeleeDamageForce( &damageInfo, dir, WorldSpaceCenter(), 0.2f );

		// Fill in the trace with some data!
		Vector vecOrigin = GetAbsOrigin();
		VectorCopy( vecOrigin, trace.startpos );
		VectorCopy( vecOrigin, trace.endpos );
		VectorCopy( dir, trace.plane.normal );
		trace.plane.normal.Negate();
		trace.plane.dist = DotProduct( trace.plane.normal, vecOrigin );
		trace.plane.type = PLANE_ANYZ;
		trace.plane.signbits = SignbitsForPlane( &trace.plane );
		trace.contents = CONTENTS_SOLID;
		trace.m_pEnt = GetWorldEntity();

		ClearMultiDamage();
		DispatchTraceAttack( damageInfo, dir, &trace ); 
		ApplyMultiDamage();
		return;
	}

	// PZs hitting the ground play a 'thud' sound, are stopped in their tracks, and can't attack.

	// Always play the sound, even if vocalizing something else already.
	if ( !IsGhost() )
	{
		if ( IsA(ZOMBIE_TANK) )
		{
			EmitSound( "HulkZombie.Thud" );
		}
		else
		{
			EmitSound( "PlayerZombie.Thud" );
		}
	}
	m_vocalizeTimer.Start( 1.0f );

	UTIL_LogPrintf( "%s landed\n", TheLog()->FormatPlayer( this ) );

	// Jumping sets stamina to approximately 1316, for comparison.  Stamina is in milliseconds.  And its more 'fatigue' than 'stamina'.
	m_flStamina = 1000.0f * ZombiePlayerZombieLandDelay.GetFloat();

	CTerrorWeapon *activeWeapon = assert_cast<CTerrorWeapon *> (GetActiveWeapon());
	if ( activeWeapon )
	{
		activeWeapon->m_flNextPrimaryAttack = gpGlobals->curtime + ZombiePlayerZombieLandDelay.GetFloat();
		activeWeapon->OnStunned( ZombiePlayerZombieLandDelay.GetFloat() );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we are firing our current weapon
 */
bool CTerrorPlayer::IsFiringWeapon( void ) const
{
	return m_lastFiredWeaponTimer.HasStarted() && m_lastFiredWeaponTimer.GetElapsedTime() < 0.5f;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsShoving( void ) const
{
	return m_lastMeleeTimer.HasStarted() && m_lastMeleeTimer.GetElapsedTime() < 1.0f;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnMobSpawned( bool isITMob )
{

}

//--------------------------------------------------------------------------------------------------------
/**
 * Called when the player has been vomited upon
 */
void CTerrorPlayer::OnVomitedUpon( CTerrorPlayer *attacker, bool attackerExploded )
{
	return Named::CTerrorPlayer_OnVomitedUpon.Invoke( [&]() -> void
	{
	if ( IsInCommentaryMode() && !IsBot() ) //never let human players become "it" during commentary.
	{
		return;
	}

	// cover the victim's view in vomit and knock their view a bit
	if ( m_vomitStart == 0.0f || m_vomitFadeStart < gpGlobals->curtime )
	{
		m_vomitStart = gpGlobals->curtime;
	}

	m_vomitFadeStart = gpGlobals->curtime + ZombieVomitFadeStart.GetFloat();

	float punchPitch = RandomFloat( ZombieVomitHitPitchMin.GetFloat(), ZombieVomitHitPitchMax.GetFloat() );
	float punchYaw = RandomFloat( ZombieVomitHitYawMin.GetFloat(), ZombieVomitHitYawMax.GetFloat() );
	QAngle punchQangle( punchPitch, punchYaw, 0 );
	SetPunchAngle( punchQangle );

	if ( !IsIT() )// Check before m_itTimer is set, because that is what IsIT looks at
	{
		// start the music for other survivors
		MobAlert alert( MobAlert::MOB_IT );
		ForEachTerrorPlayer( alert );

		// wake up the horde
		TheNextBots().OnCharacterVomitedUpon( this );

		// start the music
		GetMusic()->OnVomitedUpon();
	}

	if ( m_survivorCharacter >= 0 && m_survivorCharacter < NUM_SURVIVOR_CHARACTERS )
	{
		if ( attackerExploded )
			++m_currentStats[ m_survivorCharacter ].splats;
		else // where puked on
			++m_currentStats[ m_survivorCharacter ].vomits;
	}

	// victim becomes "it" if vomit hits them at all
	m_itSource = attacker;
	m_bAttackerExploded = attackerExploded;
	m_itTimer.Start( SurvivorItDuration.GetFloat() );

	if ( m_vomitTimer.IsElapsed() )
	{
		CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
		SpeakIfAllowed( "PlayerVomitInFace", SPEECH_PRIORITY_NORMAL );
		m_vocalizeTimer.Start( 1.5f );
	}
	
	m_vomitingPlayer = attacker;
	m_vomitTimer.Start( 3.0f );

	// Do a slow rumble that matches the blinding effect
	RumbleEffect( RUMBLE_L4D_PLAYER_VOMITTED_UPON, 0, RUMBLE_FLAG_RESTART );
	}, this, attacker, attackerExploded );
}

ConVar vomitjar_duration_survivor( "vomitjar_duration_survivor", "5", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar vomitjar_duration_infected_bot( "vomitjar_duration_infected_bot", "20", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar vomitjar_duration_infected_pz( "vomitjar_duration_infected_pz", "20", FCVAR_CHEAT | FCVAR_REPLICATED );

void CTerrorPlayer::OnHitByVomitJar( CBaseCombatCharacter *pAttacker )
{
	return Named::CTerrorPlayer_OnHitByVomitJar.Invoke( [&]() -> void
	{
	if ( IsInCommentaryMode() && !IsBot() ) //never let human players become "it" during commentary.
	{
		return;
	}

	// cover the victim's view in vomit and knock their view a bit
	if ( m_vomitStart == 0.0f || m_vomitFadeStart < gpGlobals->curtime )
	{
		m_vomitStart = gpGlobals->curtime;
	}

	m_vomitFadeStart = gpGlobals->curtime + ZombieVomitFadeStart.GetFloat();

	float punchPitch = RandomFloat( ZombieVomitHitPitchMin.GetFloat(), ZombieVomitHitPitchMax.GetFloat() );
	float punchYaw = RandomFloat( ZombieVomitHitYawMin.GetFloat(), ZombieVomitHitYawMax.GetFloat() );
	QAngle punchQangle( punchPitch, punchYaw, 0 );
	SetPunchAngle( punchQangle );

	if ( !IsIT() )// Check before m_itTimer is set, because that is what IsIT looks at
	{
		// wake up the horde
		TheNextBots().OnCharacterVomitedUpon( this );

		if ( IsOnASurvivorTeam() )
		{
			// start the music
			GetMusic()->OnVomitedUpon();

			// start the music for other survivors
			MobAlert alert( MobAlert::MOB_IT );
			ForEachTerrorPlayer( alert );
		}
	}

	// victim becomes "it" if vomit hits them at all
	m_itSource = ToTerrorPlayer( pAttacker );
	m_bAttackerExploded = false;

	if ( IsOnASurvivorTeam() )
	{
		m_itTimer.Start( vomitjar_duration_survivor.GetFloat() );

		// Say a line complaining of friendly fire vomit
		/*
		if ( m_vomitTimer.IsElapsed() )
		{
			CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
			SpeakIfAllowed( "PlayerVomitInFace", SPEECH_PRIORITY_NORMAL );
			m_vocalizeTimer.Start( 1.5f );
		}*/		
	}
	else
	{
		if ( IsBot() )
		{
			// bots get infinite
			m_itTimer.Start( vomitjar_duration_infected_bot.GetFloat() );
		}

		else
		{
			// player controlled gets a duration
			m_itTimer.Start( vomitjar_duration_infected_pz.GetFloat() );
		}
	}

	//m_vomitingPlayer = pAttacker;
	//m_vomitTimer.Start( 3.0f );
	}, this, pAttacker );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnITExpired( void )
{
	m_itTimer.Invalidate();
	SpeakIfAllowed( "PlayerVomitExpired", SPEECH_PRIORITY_NORMAL );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns the player who should get an assist for damage from this mob-spawned zombie
 */
void CTerrorPlayer::SetMobSpawnPlayer(CTerrorPlayer *spawner)
{
	m_mobSpawningPlayer = spawner;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Sets the player who should get an assist for damage from this mob-spawned zombie
 */
CTerrorPlayer *CTerrorPlayer::GetMobSpawnPlayer(void)
{
	return m_mobSpawningPlayer.Get();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return our pain-pill induced health buffer	
 */
float CTerrorPlayer::GetHealthBuffer( void ) const
{
	// calculate our decayed pain-pill health buffer
	float buffer = m_healthBuffer;
	if (buffer > 0.0f)
	{
		float decayTime = gpGlobals->curtime - m_healthBufferTime;
		buffer -= decayTime * PainPillsDecayRate.GetFloat();
		buffer = MAX( buffer, 0.0f );
	}

	if ( buffer < m_healthBufferEventTick )
	{
		// HACK HACK: Deep in the const method that gets called by several other const methods I need to modify this member
		*const_cast<int*>( &m_healthBufferEventTick ) = m_healthBufferEventTick - 5;

		IGameEvent * event = gameeventmanager->CreateEvent( "player_hurt" );
		if ( event )
		{
			event->SetInt("userid", GetUserID() );
			event->SetInt("health", MAX(0, m_iHealth) );
			event->SetInt("attacker", 0 ); // hurt by "world"

			gameeventmanager->FireEvent( event );
		}
	}

	return buffer;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Set our pain-pill induced health buffer
 */
void CTerrorPlayer::SetHealthBuffer( float value )
{
	m_healthBuffer = MAX( value, 0.0f );
	m_healthBufferTime = gpGlobals->curtime;

	// Round to nearest 5
	m_healthBufferEventTick = ( static_cast<int>( m_healthBuffer ) / 5 ) * 5;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AddHealthBuffer( float value, float maxHealth )
{
	float healthBuffer = GetHealthBuffer() + value;
	if ( m_iHealth + healthBuffer > maxHealth )
	{
		healthBuffer = maxHealth - m_iHealth;
	}

	m_healthBuffer = healthBuffer;
	m_healthBufferTime = gpGlobals->curtime;

	// Round to nearest 10
	m_healthBufferEventTick = ( static_cast<int>( m_healthBuffer ) / 5 ) * 5;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnIncapacitatedAttack( void )
{
	if ( m_vocalizeTimer.IsElapsed() && IsOnASurvivorTeam() )
	{
		CreateNoise(ZombieNoiseLevelVocalize.GetFloat());
		SpeakIfAllowed( "Player.Help", SPEECH_PRIORITY_NORMAL );
		m_vocalizeTimer.Start( 2.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnIncapacitatedAsTank( const CTakeDamageInfo& info )
{
	// Don't actually go incap/start death anim until we're done with our climb
	if ( IsMotionControlledZ( GetMainActivity() ) )
	{
		SetHealth( 1 );
		return;
	}

	Assert( !m_populatedDeathEvent );
	m_populatedDeathEvent = new KeyValues( "deathEvent" );
	TerrorGameRules()->PopulateDeathEvent( m_populatedDeathEvent, info.GetAttacker(), this, info );

	// Log the full info for debugging
	LogDamage( this, info, INCAPACITATED );

	// A Hulk that gets incap'd is doomed to just bleed out quickly for a random time as he does a dying anim.
	// Since it is an incap state, further damage will hasten his ragdolling, and as such we will take the excess 
	// damage from right now out of his incap health/time.
	m_preIncapacitatedHealth = 0;
	m_preIncapacitatedHealthBuffer = 0;

	m_isIncapacitated = true;
	m_incapacitatedCause = info.GetAttacker();
	m_incapacitatedTimer.Start();
	MakeIncapacitatedEventFromInfo( info );
	int startingHealth = ZombieHulkIncapacitatedHealth.GetInt();
	startingHealth += GetHealth() + GetHealthBuffer() - m_lastDamageHealth; // Remove the excess damage that incap is stopping from starting health
	SetHealth( startingHealth );

	EmitSound( "HulkZombie.Die" );

	CBaseCombatWeapon *weapon = GetActiveCSWeapon();
	if ( weapon )
	{
		// Hide our viewmodel, since we're going to zoom out from the body
		weapon->SetWeaponVisible( false );
	}

	DoAnimationEvent( PLAYERANIMEVENT_DIE );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::StartSurvivorDeathAnim( const CTakeDamageInfo &info )
{
	if ( !GetFlags() & FL_ONGROUND )
	{
		return false;
	}

	if ( IsIncapacitated() || IsPounceVictim() )
	{
		return false;
	}

	if ( !SurvivorDeathAnims.GetBool() )
	{
		return false;
	}

	StopRevivingSomeone( STOP_REVIVING_SOUND );
	ClearUseEntity();
	SetPushEntity( NULL );
	StopUseActions();

	DoAnimationEvent( PLAYERANIMEVENT_DIE );

	m_deathDamageInfo = info;
	m_deathDamageInfo.SetDamageForce( vec3_origin );

	Assert( !m_populatedDeathEvent );
	m_populatedDeathEvent = new KeyValues( "deathEvent" );
	TerrorGameRules()->PopulateDeathEvent( m_populatedDeathEvent, info.GetAttacker(), this, info );

	SpeakIfAllowed( "PlayerDeath", SPEECH_PRIORITY_UNINTERRUPTABLE );	// Force us to speak.
	m_vocalizeTimer.Start( 15.0f ); // don't stop speaking until dead

	return true;
}

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CTerrorPlayer::OnIncapacitatedAsSurvivor( const CTakeDamageInfo& info )
{
	return Named::CTerrorPlayer_OnIncapacitatedAsSurvivor.Invoke( [&]() -> void
	{
	bool bIncappedBySpecial = false;

	// Log the full info for debugging
	LogDamage( this, info, INCAPACITATED );

	MakeIncapacitatedEventFromInfo( info, true );

	// If this is a ledge hang, we want to record our pre-incap health state
	if ( IsHangingFromLedge() )
	{
		m_preIncapacitatedHealth = GetHealth();
		m_preIncapacitatedHealthBuffer = GetHealthBuffer();
	}
	else
	{
		m_preIncapacitatedHealth = 0;
		m_preIncapacitatedHealthBuffer = 0;
	}

	ClearUseEntity();
	SetPushEntity( NULL );

	if ( IsJockeyVictim() )
	{
		CTerrorPlayer *pJockeyAttacker = GetJockeyAttacker();

		pJockeyAttacker->OnRideEnded();
		bIncappedBySpecial = true;

		// Use a longer activation timer when incapping as a jockey
		CBaseAbility *pAbility = pJockeyAttacker->GetCustomAbility();
		if ( pAbility )
		{
			pAbility->StartActivationTimer( ZombieLeapIntervalPostIncap.GetFloat() );
		}
	}

	StopRevivingSomeone( STOP_REVIVING_SOUND );
	m_isIncapacitated = true;
	m_incapacitatedCause = info.GetAttacker();
	m_incapacitatedTimer.Start();
	IncapLog( "%s is incapacitated", this );
	SetHealth( SurvivorIncapacitatedHealth.GetInt() );
	m_incapacitatedDecayTimer.Start( INCAPACITATED_DECAY_INTERVAL );
	m_hasIncapBloodPool = false;

	CancelStagger();

	m_callForHelpTimer.Start( RandomFloat( 1.0f, 3.0f ) );

	CTerrorWeapon *weapon = GetActiveTerrorWeapon();
	if ( weapon && !weapon->IsA( WEAPON_PISTOL ) && !weapon->IsA( WEAPON_PISTOL_MAGNUM ) )
	{
		weapon->SetHolsterForcedBy( info.GetAttacker() );
		weapon->Holster( NULL );
		weapon->SetHolsterForcedBy( NULL );
	}

	// Give them a single pistol if they don't have one
	if ( !OwnsWeaponOfType( WEAPONTYPE_PISTOL ) )
	{
		// Melee weapons are unusable while incapped - hide it and give them a pistol
		CTerrorWeapon *pWeapon = ToTerrorWeapon( Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
		if ( pWeapon )
		{
			Weapon_Detach( pWeapon );

			pWeapon->AddEffects( EF_NODRAW );
			m_hRestoreSecondaryWeapon = pWeapon;
		}

		// give them a single pistol		
		GiveNamedItem( "weapon_pistol" );
	}
	
	CreateNoise(ZombieNoiseLevelVocalize.GetFloat());

	char modifiers[256] = "";
	V_strncat( modifiers, "PainLevel:Critical", sizeof( modifiers ) );
	CBaseEntity *attacker = info.GetAttacker();
	if ( attacker && attacker->IsPlayer() && attacker->GetTeamNumber() == TEAM_ZOMBIE && IsOnASurvivorTeam() )
	{
		CTerrorPlayer *terrorAttacker = ToTerrorPlayer(attacker);
		V_strncat( modifiers, ",SubjectIsA:", sizeof( modifiers ) );
		V_strncat( modifiers, ZombieClassName( terrorAttacker->GetClass() ), sizeof( modifiers ) );

		terrorAttacker->OnIncapacitatedSurvivor( GetCharacter() );
	}

	// send out messages to responsible terror players
	{ 
		CBaseEntity *inflictor = info.GetInflictor();
				
		if ( !attacker->IsPlayer() )
		{
			// either a boomer gets credit for a common infected incapping
			if ( ToTerrorPlayer(inflictor) )
			{
				HitAnnouncement announcement( L4D_INCAPACITATE_ASSIST, ToTerrorPlayer(inflictor), this );
				ForEachTerrorPlayer( announcement );
			}
		}
		// or we give the credit to the attacking PZ
		else if ( ToTerrorPlayer(attacker) )
		{
			// Don't need to do this now that we create a death msg explaining it.
// 			HitAnnouncement announcement( L4D_INCAPACITATE, ToTerrorPlayer(attacker), this );
// 			ForEachTerrorPlayer( announcement );
		}
	}

	// molotov's fire doesn't set people on fire.  it just burns them.
	// temporarily turn on the fire flag while we say our pain response.
	bool wasOnFire = IsOnFire();
	if ( info.GetDamageType() & DMG_BURN )
	{
		AddFlag( FL_ONFIRE );
		V_strncat( modifiers, ",DamageType:DMG_BURN", sizeof( modifiers ) );
	}
	SpeakIfAllowed( "PlayerIncapacitated", SPEECH_PRIORITY_NORMAL, modifiers );
	//SpeakIfAllowed( "Pain", SPEECH_PRIORITY_NORMAL, modifiers );
	if ( !wasOnFire )
	{
		RemoveFlag( FL_ONFIRE );
	}

	m_vocalizeTimer.Start( 5.0f );

	// 
	// The first time we go down is much more intense
	//
	// Exploit fix: If incapped by FF and its been a "long time" since injured by the enemy, do not increase intensity
	//
	if ( !attacker || attacker->GetTeamNumber() != TEAM_SURVIVOR || GetTimeSinceAttackedByEnemy() < SurvivorIntensityRecentEnemyDuration.GetFloat() )
	{
		if ( GetCurrentReviveCount() == 0 )
		{
			// force RELAX mode
			GetIntensity()->Increase( Intensity::MAXIMUM );
		}
		else
		{
			GetIntensity()->Increase( Intensity::EXTREME );
		}
	}


	// Let the other survivors react
	V_strncat( modifiers, ",IncapacitatedCharacter:", sizeof( modifiers ) );
	V_strncat( modifiers, SurvivorCharacterName( GetCharacter() ), sizeof( modifiers ) );
	DispatchResponseToSurvivorsWithVisibility dispatcher( "SurvivorIncapacitated", modifiers, this );
	ForEachTerrorPlayer( dispatcher );

	GetMusic()->OnDown();

	// emit event(s)
	MakeIncapacitatedEventFromInfo( info );

	if( !TheDirector->IsWitchInPlay() && TheDirector->GetWitchCount() == 1 )
	{
		// This is not desireable if a witch is in play. The hero will just try to
		// revive the victim while the witch is shredding them.
		ElectHeroicSurvivorBot();
	}

	if ( TheDirector->GetChallengeMode()->AutoReviveFromSpecialIncap() )
	{
		// If a special caused our incap, end the attack and revive ourselves immediately
		if ( IsPounceVictim() )
		{
			GetPounceAttacker()->OnPounceEnded();
			bIncappedBySpecial = true;
		}

		if( IsCarryVictim() )
		{
			GetCarryAttacker()->OnCarryEnded( true, false );
			bIncappedBySpecial = true;
		}

		if ( IsTongueVictim() )
		{
			GetTongueOwner()->ReleaseTongueVictim();
			bIncappedBySpecial = true;
		}

		if ( IsPummelVictim() )
		{
			GetPummelAttacker()->OnPummelEnded( true );
			bIncappedBySpecial = true;
		}

		// Jockey ride was already handled above
		
		if ( bIncappedBySpecial )
		{
			OnRevived();
			
			// Revive timer gives us a grace period during which the PZ will retreat
			m_selfReviveTimer.Start( 5.f );
		}
	}
	}, this, info );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::MakeIncapacitatedEventFromInfo( const CTakeDamageInfo& info, bool startOfProcess )
{
	IGameEvent *event = NULL;
	if ( startOfProcess )
	{
		event = gameeventmanager->CreateEvent( "player_incapacitated_start" );
		m_checkpointIncaps++;
	}
	else
	{
		event = gameeventmanager->CreateEvent( "player_incapacitated" );
	}

	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		if ( info.GetAttacker() && info.GetAttacker()->IsPlayer() )
		{
			const char *weaponName = "";

			CBasePlayer *player = ToBasePlayer( info.GetAttacker() );
			CBaseEntity *pInflictor = info.GetInflictor();
			if ( pInflictor )
			{
				if ( pInflictor == player )
				{
					// If the inflictor is the killer,  then it must be their current weapon doing the damage
					if ( player->GetActiveWeapon() )
						weaponName = player->GetActiveWeapon()->GetClassname();
				}
				else
				{
					if ( ToTerrorPlayer(pInflictor) && ToTerrorPlayer(pInflictor)->IsA(ZOMBIE_BOOMER) )
					{
						// Boomer damage is special cased for scoring hits like this.  Attacker is person who popped him, inflictor is him
						weaponName = "boomer";
					}
					else
					{
						weaponName = STRING( pInflictor->m_iClassname );  // it's just that easy
					}
				}
			}

			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
				weaponName += 7;
			else if ( strncmp( weaponName, "pipe_bomb", 9 ) == 0 )	//"pipe_bomb_projectile"	
				weaponName = "pipe_bomb";
			else if ( strncmp( weaponName, "flashbang", 9 ) == 0 )	//"flashbang_projectile"
				weaponName = "flashbang";
			else if ( strncmp( weaponName, "smokegrenade", 12 ) == 0 )	//"smokegrenade_projectile"
				weaponName = "smokegrenade";

			event->SetString( "weapon", weaponName );

			event->SetInt( "attacker", player->GetUserID() );
		}
		else if ( info.GetAttacker() )
		{
			event->SetInt( "attackerentid", info.GetAttacker()->entindex() );
		}

		event->SetInt( "type", info.GetDamageType() );

		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StartTug( CTerrorPlayer *victim )
{
	if ( !victim->IsIncapacitatedOnGround() )
		return;

	if ( victim->IsBeingRevived() )
		return;

	m_tugTarget = victim;

	DoAnimationEvent( PLAYERANIMEVENT_TUG );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StartDragging( CTerrorPlayer *toBeDragged )
{
	if ( !toBeDragged->IsIncapacitatedOnGround() || toBeDragged->IsBeingDragged() )
		return;

	if ( toBeDragged->IsBeingRevived() )
	{
		if ( !SurvivorReviveContinuousFire.GetBool() )
		{
			return;
		}

		if ( toBeDragged->GetRevivingPlayer() != this )
		{
			return;
		}
	}

	if ( m_dragTarget.Get() )
	{
		// Let go of the other guy
		StopDragging();
	}

	StopRevivingSomeone( STOP_REVIVING_SOUND );

	m_dragTarget = toBeDragged;

	if ( toBeDragged )
	{
		toBeDragged->StartGettingDraggedBy( this );

		// Don't need to fiddle weapon, since PostThink will notice that dragging somebody makes rifles unusable, and will switch.
	}

	IGameEvent *event = gameeventmanager->CreateEvent( "drag_begin" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "subject", toBeDragged->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StartGettingDraggedBy( CTerrorPlayer *dragger )
{
	m_dragOwner = dragger;

	if ( dragger )
	{
		const int NUM_BREADCRUMBS = 10;
		// Our dragger is going to leave breadcrumbs for us to follow so we stay on his path.  So at the start, 
		// we need to seed the path with crumbs from us to him.
		m_dragPath.EnsureCapacity( NUM_BREADCRUMBS );
		Vector startSpot = GetAbsOrigin();
		Vector endSpot = dragger->GetAbsOrigin();
		Vector travelVector = endSpot - startSpot;
		Vector travelIncrement = travelVector / NUM_BREADCRUMBS;
		for( int crumbIndex = 1; crumbIndex <= NUM_BREADCRUMBS; crumbIndex++ )
		{
			m_dragPath.AddToTail( startSpot + (crumbIndex * travelIncrement) );
		}

		// Every time this changes, we eat a crumb, and add a new one to the end.  Linked list handles being circular automatically.
		m_dragOwnerLastPosition = dragger->GetAbsOrigin();
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StopDragging( void )
{
	if ( m_dragTarget.Get() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "drag_end" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "subject", m_dragTarget.Get()->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		m_dragTarget.Get()->StopBeingDragged();
		m_dragTarget.Set( NULL );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StopBeingDragged( void )
{
	if ( m_dragOwner != NULL )
	{
		m_dragOwner = NULL;
	}
	m_dragPath.Purge();
}

//--------------------------------------------------------------------------------------------------------
/**
 * A friend begins reviving us
 */
void CTerrorPlayer::StartReviving( CTerrorPlayer *reviveTarget )
{
	if ( reviveTarget->IsBeingRevived() || !reviveTarget->IsIncapacitatedRevivable() || reviveTarget->IsPounceVictim() )
		return;

	if ( m_reviveTarget.Get() != NULL )
		return;

	const float WitchDelay = 2.0f;	// don't revive incaps while witch is attacking them (approximated as being within this long after being hurt by a live witch)
	if ( GetLastDamageTime() + WitchDelay > gpGlobals->curtime )
	{
		CBaseEntity *attacker = GetLastDamageInfo().GetAttacker();
		if ( attacker && attacker->MyInfectedPointer() && attacker->MyInfectedPointer()->IsA( ZOMBIE_WITCH ) )
		{
			if ( attacker->IsAlive() )
			{
				return;
			}
		}
	}

	// release Tongues attached to us (ie: ledge hanging)
	if ( reviveTarget->GetTongueOwner() )
	{
		reviveTarget->GetTongueOwner()->AbilityDebug( reviveTarget, "Tongue letting because victim is being revived" );
		reviveTarget->GetTongueOwner()->ReleaseTongueVictim();
	}

	if ( reviveTarget == this )
	{
		m_reviveKey = 0;
	}
	else
	{
		m_reviveKey = (m_nButtons & REVIVE_KEY_MASK);
	}

	StopDragging();
	reviveTarget->StopBeingDragged();

	IncapLog( "%s starts reviving %s", this, reviveTarget );
	m_reviveTarget = reviveTarget;
	reviveTarget->m_reviveOwner = this;

	IGameEvent *event = gameeventmanager->CreateEvent( "revive_begin" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "subject", reviveTarget->GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	if ( reviveTarget->GetAbsOrigin().z > WorldSpaceCenter().z )
	{
		DoAnimationEvent( PLAYERANIMEVENT_HEAL_INCAPACITATED_ABOVE_START );
	}
	else
	{
		DoAnimationEvent( PLAYERANIMEVENT_HEAL_INCAPACITATED_START );
	}
	reviveTarget->DoAnimationEvent( PLAYERANIMEVENT_REVIVE_START );

	CTerrorWeapon *weapon = assert_cast< CTerrorWeapon *>(GetActiveCSWeapon());
	if ( weapon )
	{
		weapon->AbortReload();
	}

	float reviveDuration = SurvivorReviveDuration.GetFloat();

	if ( IsAdrenalineActive() )
	{
		reviveDuration *= adrenaline_revive_speedup.GetFloat();
	}

	SetProgressBarTime( reviveDuration );
	m_reviveTarget.Get()->SetProgressBarTime( reviveDuration );
	CFmtStr subject( "subject:%s", SurvivorCharacterName( reviveTarget->GetCharacter() ) );

	// pass along the correct subject as a modifier to all speech
	if ( m_reviveTarget.Get() == this )
	{
		// Picking self up from ledge grab
		SpeakIfAllowed( "PlayerHeal", SPEECH_PRIORITY_UNINTERRUPTABLE );
	}
	else if ( m_reviveTarget.Get()->m_currentReviveCount >= TheDirector->GetSurvivorMaxIncapacitatedCount()-1 )
	{
		if ( reviveTarget->IsHangingFromLedge() )
		{
			SpeakIfAllowed( "PlayerLedgeSaveCritical", SPEECH_PRIORITY_UNINTERRUPTABLE, subject );
		}
		else
		{
			SpeakIfAllowed( "PlayerReviveFriendCritical", SPEECH_PRIORITY_UNINTERRUPTABLE, subject );
		}
	}
	else
	{
		if ( reviveTarget->IsHangingFromLedge() )
		{
			SpeakIfAllowed( "PlayerLedgeSave", SPEECH_PRIORITY_UNINTERRUPTABLE, subject );
		}
		else
		{
			SpeakIfAllowed( "PlayerReviveFriend", SPEECH_PRIORITY_UNINTERRUPTABLE, subject );
		}
	}

	m_reviveTimer.Start( reviveDuration );
	EyeVectors( &m_reviveInitialForward );
	m_reviveOrigin = GetAbsOrigin();
	SetAbsVelocity( vec3_origin );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StopBeingRevived( bool stopSound )
{
	SetProgressBarTime( 0 );

	CTerrorPlayer *reviveOwner = m_reviveOwner.Get();
	if ( reviveOwner )
	{
		DoAnimationEvent( PLAYERANIMEVENT_REVIVE_CANCEL );
		reviveOwner->DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
		reviveOwner->m_reviveTarget.Set( NULL );
		reviveOwner->SetProgressBarTime( 0 );

		if ( stopSound )
		{
			reviveOwner->EmitSound( "Player.StopVoice" );	// stop the revive monologue that should be playing
		}
	}

	m_reviveOwner.Set( NULL );

	StopUseActions();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StopRevivingSomeone( bool stopSound )
{
	SetProgressBarTime( 0 );

	CTerrorPlayer *pReviveTarget = m_reviveTarget.Get();

	if ( pReviveTarget )
	{
		DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
		pReviveTarget->DoAnimationEvent( PLAYERANIMEVENT_REVIVE_CANCEL );
		pReviveTarget->m_reviveOwner.Set( NULL );
		pReviveTarget->SetProgressBarTime( 0 );

		const bool bUnfinished = stopSound;

		if ( stopSound )
		{
			EmitSound( "Player.StopVoice" );	// stop the revive monologue that should be playing
		}

		IGameEvent *event = gameeventmanager->CreateEvent( "revive_end" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "subject", pReviveTarget->GetUserID() );
			event->SetBool( "ledge_hang", pReviveTarget->IsHangingFromLedge() );
			gameeventmanager->FireEvent( event );
		}

		if ( bUnfinished )
		{
			// queue a complaint on the unrevived patient
			// fire a HealInterrupted concept on the aggrieved patient
		
			AI_CriteriaSet crit;
			crit.AppendCriteria( "Subject", SurvivorCharacterName( GetCharacter() ) );
			crit.AppendCriteria( "LedgeHang", pReviveTarget->IsHangingFromLedge() ? "1" : "0" );
			QueueSpeak( "ReviveMeInterrupted", pReviveTarget, 0.2f, crit, this );
	
		}
	}
	m_reviveTarget.Set( NULL );

	StopUseActions();
}

ConVar defibrillator_return_to_life_time( "defibrillator_return_to_life_time", "3.0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
// It's alive! It's alive!
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnRevivedByDefibrillator( CTerrorPlayer *pSavior, CSurvivorDeathModel *pDeathModel )
{
	// Save some settings that we'll restore after Spawn()
	bool bWasIdleWhenKilled = WasIdleWhenTakingOverBot();

	// Flag to not do certain things in the very long spawn process - eg, GiveDefaultItems
	m_bBeingRevivedByDefibrillator = true;

	State_Transition( STATE_ACTIVE );
	Spawn();

	m_bBeingRevivedByDefibrillator = false;

	Teleport( &pDeathModel->GetAbsOrigin(), &pDeathModel->GetAbsAngles(), &vec3_origin );
		
	SetHealth( ZombieSurvivorRespawnHealth.GetInt() );
	ApplyHealthModifications();

	SpeakIfAllowed( "RevivedByDefibrillator", SPEECH_PRIORITY_NORMAL );

	// queue up a "thank you" to play in one second
	AI_CriteriaSet crit;
	crit.AppendCriteria( "Subject", SurvivorCharacterName( pSavior->GetCharacter() ) );
	QueueSpeak( "RevivedByDefibrillatorDelayed", this, 1.0f, crit, pSavior );

	if ( CTerrorGameRules::IsVersusMode() )
	{
		// Our return to life will affect the versus scores
		TerrorGameRules()->IncrementVersusDefibsUsed();
		TerrorGameRules()->RecomputeTeamScores( false );
	}

	UTIL_Remove( pDeathModel );

	// Now we play our get up from dead pose animation, keep us in third person for the duration
	float flDuration = defibrillator_return_to_life_time.GetFloat();
	StartUseAction( USE_ACTION_RETURN_TO_LIFE, this, flDuration, false );
	m_getUpFromDefibTimer.Start( flDuration );

	if ( bWasIdleWhenKilled )
	{
		// If a human was idle when his bot died, he'll be swapped in.  When he's rescued, throw him
		// back into idle mode.  If he's returned in the meantime, it'll be a little jarring, but Spawn
		// resets the idle duration, so the alternative would be to make him wait 60 seconds to go
		// idle again.
		GoAFKAfterDuration( 1.0 );
	}

	if ( CTerrorGameRules::IsCoopMode() )
	{
		if ( GetDifficulty() == DIFFICULTY_EASY || GetDifficulty() == DIFFICULTY_NORMAL )
		{
			// don't immediately attack the freshly rescued Survivor - max out their intensity so the Director goes into RELAX
			GetIntensity()->Increase( Intensity::MAXIMUM );
		}
	}

	if ( m_hRestoreSecondaryWeapon.Get() != NULL )
	{
		// remove the weapon in secondary slot and restore their real secondary
		CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
		if ( pWeapon )
		{
			Weapon_Detach( pWeapon );
			UTIL_Remove( pWeapon );
		}

		CTerrorWeapon *pRestoreWeapon = m_hRestoreSecondaryWeapon.Get();
		if ( pRestoreWeapon )
		{
			pRestoreWeapon->RemoveEffects( EF_NODRAW );
			BumpWeapon( pRestoreWeapon );
			m_hRestoreSecondaryWeapon = NULL;
		}
	}

	GetMusic()->OnRevivedFromDeath();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScriptReviveByDefibrillator( void )
{
	for ( int i = 0; i < g_DeadSurvivors.Count(); i++ )
	{
		CSurvivorDeathModel *pDeadSurvivor = g_DeadSurvivors.Element(i);
		if ( !pDeadSurvivor )
			continue;

		if ( pDeadSurvivor->GetPlayer() == this )
		{
			OnRevivedByDefibrillator( this, pDeadSurvivor );
			break;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateHealingGnome( void )
{
	// If we have the gnome (m_bGnomeHealTarget == true) and we're in the Healing Gnome mutation and as an extra safety
	// guard, we have a valid m_fLastGnomeHealTime value (set in SetGnomeHealTarget and is the gpGlobals->curtime)
	if ( m_bGnomeHealTarget && TheDirector->GetChallengeMode()->HealingGnome() && m_fLastGnomeHealTime > -1.f )
	{
		float fTimeDiff = gpGlobals->curtime - m_fLastGnomeHealTime;
		m_fLastGnomeHealTime = gpGlobals->curtime;

		// Based on time, how much health should we replenish
		float fHealthRemainder = (fTimeDiff * sv_healing_gnome_replenish_rate.GetFloat() );
		AddHealthBuffer( fHealthRemainder, GetMaxHealth() );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateDefibrillatorGetUp( void )
{
	if ( m_getUpFromDefibTimer.IsElapsed() )
	{
		StopUseActions();
		m_getUpFromDefibTimer.Invalidate();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::DoUseActionAnimationEvents( TerrorPlayerUseAction action, CBaseEntity *target )
{
	if ( target == this )
	{
		PlayerAnimEvent_t animEvent = PLAYERANIMEVENT_INVALID;

		switch( action )
		{
		case USE_ACTION_RETURN_TO_LIFE:
			animEvent = PLAYERANIMEVENT_REVIVE_FROM_DEATH;
			break;

		case USE_ACTION_OPEN_UPGRADEPACK_INCENDIARY:
		case USE_ACTION_OPEN_UPGRADEPACK_EXPLOSIVE:
			animEvent = PLAYERANIMEVENT_USE_UPGRADEPACK;
			break;

		default:
			animEvent = PLAYERANIMEVENT_HEAL_SELF_START;
			break;
		}

		if ( animEvent != PLAYERANIMEVENT_INVALID )
		{
			DoAnimationEvent( animEvent );
		}
	}
	else
	{
		PlayerAnimEvent_t animEvent = PLAYERANIMEVENT_INVALID;

		switch( action )
		{
		case USE_ACTION_DEFIBRILLATOR:
			animEvent = PLAYERANIMEVENT_USE_DEFIBRILLATOR;
			break;

		case USE_ACTION_GAS_CAN:
			animEvent = PLAYERANIMEVENT_USE_GAS_CAN_START;
			break;

		case USE_ACTION_COLA_BOTTLES:
			animEvent = PLAYERANIMEVENT_USE_COLA_START;
			break;

		default:
			animEvent = PLAYERANIMEVENT_HEAL_FRIEND_START;
			break;
		}

		if ( animEvent != PLAYERANIMEVENT_INVALID )
		{
			DoAnimationEvent( animEvent );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ModifyUseActionProgress( const float flProgress, const float flDuration )
{
	CTerrorPlayer *pActionOwner = m_useActionOwner.Get();
	CTerrorPlayer *pActionTarget = ToTerrorPlayer( m_useActionTarget.Get() );

	if ( pActionOwner )
	{
		pActionOwner->SetProgressBarTime( flDuration );
		pActionOwner->SetProgressBarStartTime( pActionOwner->m_flSimulationTime - flProgress );

	}
	if ( pActionTarget )
	{
		pActionTarget->SetProgressBarTime( flDuration );
		pActionTarget->SetProgressBarStartTime( pActionTarget->m_flSimulationTime - flProgress );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StartUseAction( TerrorPlayerUseAction action, CBaseEntity *target, float flDuration, bool bShowProgressBar /*= true*/ )
{
	return Named::CTerrorPlayer_StartUseAction.Invoke( [&]() -> void
	{
	if ( !target )
		return;

	if ( IsDominatedBySpecialInfected() )
		return;

	CTerrorPlayer *pTargetPlayer = ( target->IsPlayer() ) ? ToTerrorPlayer( target ) : NULL;

	if ( pTargetPlayer && pTargetPlayer->GetCurrentUseAction() != USE_ACTION_NONE )
		return;

	// are we already performing another UseAction? 
	if ( IsPerformingAction() || IsActionBeingPerformedOnMe() )
		return;

	if ( GetGroundEntity() != NULL )
	{
		SetAbsVelocity( vec3_origin );
		SetSequence( 0 );
	}

	// Msg( "(%.1f) Start use action (%d) on %s\n", gpGlobals->curtime, (int)action, GetPlayerName() );

	if ( bShowProgressBar )
	{
		SetProgressBarTime( flDuration );
	}

	m_useActionOwner = this;
	m_useActionTarget = target;
	m_iCurrentUseAction = action;

	DoUseActionAnimationEvents( action, target );

	if ( pTargetPlayer && pTargetPlayer != this )
	{
		pTargetPlayer->SetProgressBarTime( flDuration );
		pTargetPlayer->m_useActionOwner = this;
		pTargetPlayer->m_useActionTarget = target;
		pTargetPlayer->m_iCurrentUseAction = action;
	}
	}, this, action, target, flDuration, bShowProgressBar );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::StopUseActions( void )
{
	// In my use action, I am either the target or the owner, or both.
	// Clean up both just to be sure.

	// Msg( "(%.1f) StopUseActions on %s\n", gpGlobals->curtime, GetPlayerName() );

	// Get these pointers now, because we're going to clear out the handles.
	CTerrorPlayer *pActionOwner = m_useActionOwner.Get();
	CBaseEntity *pActionTarget = m_useActionTarget.Get();

	if ( pActionOwner )
	{
		if ( pActionOwner->GetActiveTerrorWeapon() )
		{
			pActionOwner->GetActiveTerrorWeapon()->SuppressHelpingHands();
		}
		pActionOwner->SetProgressBarTime( 0 );
		pActionOwner->m_useActionTarget.Set( NULL );
		pActionOwner->m_useActionOwner.Set( NULL );
		pActionOwner->m_iCurrentUseAction = USE_ACTION_NONE;
	}

	if ( pActionTarget && pActionTarget->IsPlayer() && pActionTarget != pActionOwner )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( pActionTarget );

		pTargetPlayer->SetProgressBarTime( 0 );
		pTargetPlayer->m_useActionTarget.Set( NULL );
		pTargetPlayer->m_useActionOwner.Set( NULL );
		pTargetPlayer->m_iCurrentUseAction = USE_ACTION_NONE;
	}
}

ConVar action_progress_reset_interval( "action_progress_reset_interval", "1.0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResetActionProgress( void )
{
	if ( m_flLastActionResetTime + action_progress_reset_interval.GetFloat() > gpGlobals->curtime )
		return;

	m_flLastActionResetTime = gpGlobals->curtime;

	CTerrorPlayer *pActionOwner = m_useActionOwner.Get();
	if ( pActionOwner )
	{
		pActionOwner->ResetProgressBar();
		CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >( GetActiveWeapon() );
		if ( pBackpackItem )
		{
			pBackpackItem->ResetActionProgress();
		}
	}

	CBaseEntity *pActionTarget = m_useActionTarget.Get();
	if ( pActionTarget && pActionTarget->IsPlayer() && pActionTarget != pActionOwner )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( pActionTarget );
		pTargetPlayer->ResetProgressBar();
	}

	DoUseActionAnimationEvents( pActionOwner->GetCurrentUseAction(), pActionTarget );
}

//--------------------------------------------------------------------------------------------------------
static bool UTIL_IsSpaceEmptyForTeam( Vector *origin, const Vector &vMin, const Vector &vMax, int teamNumber )
{
	// Make sure the spot is empty
	trace_t trace;
	CTraceFilterSkipTeam traceFilter( NULL, COLLISION_GROUP_NONE, teamNumber );
	UTIL_TraceHull( *origin, *origin, vMin, vMax, MASK_SURVIVORSOLID, &traceFilter, &trace );

	bool bClear = ( trace.fraction == 1 && trace.allsolid != 1 && (trace.startsolid != 1) );
	if ( bClear )
	{
		// Drop to ground
		Vector endPos = *origin;
		endPos.z -= HalfHumanHeight;
		UTIL_TraceHull( *origin, endPos, vMin, vMax, MASK_SOLID, &traceFilter, &trace );
		*origin = trace.endpos;

		// Make sure there's ground underneath
		if ( trace.fraction == 1.0f || trace.plane.normal.z < 0.7f )
		{
			return false;	// nothing standable underneath
		}
	}

	return bClear;
}


//--------------------------------------------------------------------------------------------------------
Vector FindSafeStandingPosition( CTerrorPlayer *player, const Vector &fallbackPosition, TerrorNavArea *area )
{
	int teamNumber = player->GetTeamNumber();
	Vector origin = player->GetAbsOrigin();
	const Vector mins = player->IsDucked() ? VEC_DUCK_HULL_MIN : VEC_HULL_MIN;
	const Vector maxs = player->IsDucked() ? VEC_DUCK_HULL_MAX : VEC_HULL_MAX;

	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin = player->GetAbsOrigin();
	origin.x += StepHeight;
	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin = player->GetAbsOrigin();
	origin.x -= StepHeight;
	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin = player->GetAbsOrigin();
	origin.y += StepHeight;
	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	origin = player->GetAbsOrigin();
	origin.y -= StepHeight;
	origin.z += StepHeight;
	if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
		return origin;

	const float MaxFixupDistance = VEC_HULL_MAX.x * 2 - 1; // not quite far enough to teleport through walls
	if ( area && !area->IsBlocked( TEAM_SURVIVOR ) )
	{
		origin = area->GetCenter();

		Vector offset( origin - fallbackPosition );
		float offsetLen = offset.NormalizeInPlace();
		offsetLen = MIN( offsetLen, MaxFixupDistance );

		origin = fallbackPosition + offset * offsetLen;
		origin.z += StepHeight;

		if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
			return origin;

		for ( int i=0; i<NUM_CORNERS; ++i )
		{
			origin = area->GetCorner( (NavCornerType)i );

			offset = origin - fallbackPosition;
			offsetLen = offset.NormalizeInPlace();
			offsetLen = MIN( offsetLen, MaxFixupDistance );

			origin = fallbackPosition + offset * offsetLen;
			origin.z += StepHeight;

			if ( UTIL_IsSpaceEmptyForTeam( &origin, mins, maxs, teamNumber ) )
			{
				return origin;
			}
		}
	}

	return fallbackPosition;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLedgeMoved( void )
{
	// we can't hang onto a ledge that moved/broke
	m_canLetGoOfLedge = true;
	OnRevived();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnRevived( void )
{
	return Named::CTerrorPlayer_OnRevived.Invoke( [&]() -> void
	{
	if ( !IsAlive() || !IsIncapacitatedRevivable() )
	{
		return;
	}

	bool lettingGo = false;
	if ( IsHangingFromLedge() && !IsBeingRevived() && m_canLetGoOfLedge )
	{
		lettingGo = true;
		GetMusic()->OnDroppedFromLedgeHang();
	}
	else if ( IsHangingFromLedge() )
	{
		GetMusic()->OnSavedFromLedgeHang();
	}

	CTerrorPlayer *healer = m_reviveOwner.Get();
	if ( !healer )
		healer = this; // cheat commands

	++healer->m_checkpointReviveOtherCount;

	// Fade out "Down and Beaten" music
	if ( m_downAndBeatenTimer.HasStarted() && m_downAndBeatenTimer.IsElapsed() )
	{
		m_downAndBeatenTimer.Invalidate();
		GetMusic()->OnDownAndBeatenEnded();
	}

	// Fade out "Bleeding out" music
	if ( m_bleedingOutActive )
	{
		m_bleedingOutActive = false;
		GetMusic()->OnBleedingOutEnded();
	}
	else
	{
		GetMusic()->OnDownEnded();
	}

	int incapHealth = GetHealth();

	if ( lettingGo )
	{
//		IncapLog( "%s is letting go", this );   I don't know what kind of string this wants to log, but I'm guessing it doesn't want to pass the THIS pointer!!!!!
	}
	else
	{
//		IncapLog( "%s is revived by %s", this, healer );
	}
	m_isIncapacitated = false;
	m_incapacitatedCause = NULL;
	m_incapacitatedTimer.Invalidate();

	m_isGoingToDie = true;
	SetHealth( 1 );
	// We get less fake health each time we get revived.
	int reviveHealth = survivor_revive_health.GetInt();
	reviveHealth = MAX( 1, reviveHealth );
	SetHealthBuffer( reviveHealth );

	bool bLastLife = false;

	if ( !IsHangingFromLedge() )
	{
		++m_currentReviveCount;
		++m_missionReviveCount;

		if ( IsOnThirdStrike() )
		{
			bLastLife = true;
			m_bIsOnThirdStrike = true;
			EmitPrivateSound( "Player.Heartbeat" );
			TrackSound( "Player.Heartbeat" );
		}

		// IncapLog( UTIL_VarArgs( "%s has been revived %d times now.", "%s", m_currentReviveCount), this );
	}

	if ( !lettingGo )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "revive_success" );
		if ( event )
		{
			event->SetInt( "userid", healer->GetUserID() );
			event->SetInt( "subject", GetUserID() );
			event->SetBool( "ledge_hang", IsHangingFromLedge() );
			event->SetBool( "lastlife", bLastLife );
			gameeventmanager->FireEvent( event );
		}

		// queue myself to thank the healer next frame
		{
			AI_CriteriaSet crit;
			crit.AppendCriteria( "Subject", SurvivorCharacterName( healer->GetCharacter() ) );
			crit.AppendCriteria( "ReviveType", IsHangingFromLedge() ? "Ledge" : "Incap" );
			Speak( "RevivedByFriend", &crit );
		}
	}
	else
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_ledge_release" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	healer->SetProgressBarTime( 0 );

	StopBeingRevived();

	if ( m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer > 1 )
	{
		// Scale health based on how much we had before, and how long we were left out to dry
		float incapPercent = incapHealth / SurvivorIncapacitatedHealth.GetFloat();
		int drainedHealth = ( m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer ) * incapPercent;
		if ( drainedHealth > 1 )
		{
			int damage = m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer - drainedHealth;
			if ( m_preIncapacitatedHealthBuffer > damage )
			{
				SetHealthBuffer( m_preIncapacitatedHealthBuffer - damage );
				SetHealth( m_preIncapacitatedHealth );
			}
			else
			{
				SetHealthBuffer( 0 );
				SetHealth( m_preIncapacitatedHealth + m_preIncapacitatedHealthBuffer - damage );
			}
			m_isGoingToDie = false;
			RecordDamageTaken( "world", damage );
		}
	}

	if ( IsHangingFromLedge() )
	{
		if ( lettingGo )
		{
			SetAbsOrigin( m_fallPos );
		}
		else
		{
			Vector origin = FindSafeStandingPosition( this, m_hangStandPos, m_grabArea );
			SetAbsOrigin( origin );
			const float LedgeReviveNoAvoidanceDuration = 2.0f;
			m_noAvoidanceTimer.Start( LedgeReviveNoAvoidanceDuration );
		}
		m_isHangingFromLedge = false;
		ResetLightingOrigin();
		m_isFallingFromLedge = false;
		m_canLetGoOfLedge = false;
		SetMoveType( MOVETYPE_WALK );
	}
	else
	{
		const float ReviveInvulnerabilityDuration = 2.0f;
		m_invulnerabilityTimer.Start( ReviveInvulnerabilityDuration );
	}

	if ( m_hRestoreSecondaryWeapon.Get() != NULL )
	{
		// remove the weapon in secondary slot and restore their real secondary
		CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
		if ( pWeapon )
		{
			Weapon_Detach( pWeapon );
			UTIL_Remove( pWeapon );
		}

		CTerrorWeapon *pRestoreWeapon = m_hRestoreSecondaryWeapon.Get();
		if ( pRestoreWeapon )
		{
			BumpWeapon( pRestoreWeapon );
			m_hRestoreSecondaryWeapon = NULL;
		}
	}

	CBaseCombatWeapon *weapon = Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	if ( weapon && weapon->HasAmmo() )
	{
		Weapon_Switch( weapon );
	}
	else if ( GetActiveWeapon() )
	{
		GetActiveWeapon()->Deploy();
	}

	DoAnimationEvent( PLAYERANIMEVENT_REVIVE_END );
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPlayerUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CTerrorPlayer *player = ToTerrorPlayer( pActivator );
	if ( !player )
		return;

	if ( IsAlive() && IsIncapacitated() && IsOnASurvivorTeam() )
	{
		if ( m_reviveOwner.Get() != NULL )
		{
			if ( m_reviveOwner.Get() != player )
			{
				return;
			}
		}

		if ( !player->IsOnASurvivorTeam() )
			return;

		if ( player->IsIncapacitated() ||
			player->IsFiringWeapon() ||
			player->IsShoving() )
		{
			return;
		}

		if ( player->IsTongueVictim() || player->IsPounceVictim() || player->IsJockeyVictim() || player->IsPummelVictim() )
		{
			return;
		}

		if ( player->IsRevivingSomeone() )
		{
			return;
		}

		if ( player->IsDraggingSomeone() )
		{
			if ( player->m_dragTarget.Get() == this && (player->m_afButtonPressed & IN_USE) )
			{
				// stop dragging in favor of reviving
				player->StartReviving( this );
			}
			return;
		}

		if ( m_reviveOwner.Get() == NULL )
		{
			player->StartReviving( this );
		}

		return;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLadderMount( void )
{
	StopTrackedSound( "Player.Fall" );
	ClearUseEntity();
	SetPushEntity( NULL );
	if ( !g_Zone.SkipMountHolster && IsOnASurvivorTeam() && GetActiveWeapon() != NULL )
	{
		GetActiveWeapon()->Holster();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLadderDismount( void )
{
	if ( IsOnASurvivorTeam() && GetActiveWeapon() != NULL )
	{
		if ( !g_Zone.SkipDismountDeploy )
			GetActiveWeapon()->Deploy();
		if ( IsIncapacitated() )
		{
			if ( HasSecondaryWeapon() )
				Weapon_Switch( Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
// Pick up this player and throw them through the air. (Survivors only right now)
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Fling( const Vector &input_force, PlayerAnimEvent_t event,
	CBaseCombatCharacter *pResponsibleEntity, float flTimeInExternalView )
{
	auto runOriginal = [&]( const Vector &force ) -> void
	{
	SetGroundEntity( NULL );

	trace_t trace;
	Vector start = GetAbsOrigin();
	Vector end = start + Vector( 0, 0, 18 );
	UTIL_TraceEntity( this, start, end, PlayerSolidMask(), this, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );
	if ( trace.fraction == 1.0f && !trace.startsolid && !trace.allsolid )
	{
		SetAbsOrigin( trace.endpos );
	}

	ApplyAbsVelocityImpulse( force );
	SetResponsibleForAirMovement( pResponsibleEntity );
	DoAnimationEvent( event );
	ClearUseEntity();

	if ( IsTongueVictim() )
	{
		GetTongueOwner()->ReleaseTongueVictim();
	}

	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	if( flTimeInExternalView > 0.0f )
	{
		ForceExternalView( flTimeInExternalView );
	}
	};
	if ( Named::CTerrorPlayer_Fling.m_Listener )
	{
		Vector force = input_force;
		return Named::CTerrorPlayer_Fling.Invoke( [&]() { return runOriginal( force ); },
			this, force, event, pResponsibleEntity, flTimeInExternalView );
	}
	return runOriginal( input_force );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns a string representation of the zombie class.
 */
const char *CTerrorPlayer::GetClassString( void ) const
{
	return ZombieClassName( GetClass() );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return the type of zombie 'them' is, or NUM_ZOMBIE_CLASSES if not
 */
ZombieClassType CTerrorPlayer::ClassifyZombie( CBaseEntity *them ) 
{
	if ( them->GetTeamNumber() != TEAM_ZOMBIE )
	{
		return NUM_ZOMBIE_CLASSES;
	}

	if ( them->IsPlayer() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( them );
		return player->GetClass();
	}

	Infected *infected =  them->MyInfectedPointer();
	if ( infected )
	{
		return infected->GetClass();
	}

	return NUM_ZOMBIE_CLASSES;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetPreSpawnClass( ZombieClassType newClass )
{
	m_zombieClass = newClass;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetClass( ZombieClassType newClass )
{
	return Named::CTerrorPlayer_SetClass.Invoke( [&]() -> void
	{
	static int s_zombieID = 0;

	// Class is the type of zombie you are.  It means nothing to survivors.  Maybe survivors will eventually use the CS Class system for skins
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( ++s_zombieID > 1024 )
	{
		s_zombieID = 1;
	}

	m_spawnID = s_zombieID;

	// Set our class
	m_zombieClass = newClass;

	// Make sure our help text will show
	if ( m_pHintMessageQueue )
	{
		m_pHintMessageQueue->Reset();
	}

	// Remove any tinting
	m_nRenderMode = kRenderNormal;
	m_nRenderFX = kRenderFxNone;
	SetRenderColor( 255, 255, 255 );
	SetRenderAlpha( 255 );

	SetModelFromClass();

	//TODO: most of this switch statement is redundant...
	switch( newClass )
	{
	case ZOMBIE_BOOMER:
		{
			m_iHealth = ZombieExplodingHealth.GetFloat();
			m_iMaxHealth = ZombieExplodingHealth.GetFloat();

			GiveNamedItem( "weapon_boomer_claw" );
			break;
		}

	case ZOMBIE_TANK:
		{
			m_iHealth = TheDirector->GetTankHealth();
			m_iMaxHealth = m_iHealth;

			GiveNamedItem("weapon_tank_claw");
			break;
		}

	case ZOMBIE_SMOKER:
		{
			m_iHealth = ZombieGasHealth.GetFloat();
			m_iMaxHealth = ZombieGasHealth.GetFloat();

			GiveNamedItem("weapon_smoker_claw");
			break;
		}

	case ZOMBIE_HUNTER:
		{
			m_iHealth = ZombieHunterHealth.GetFloat();
			m_iMaxHealth = ZombieHunterHealth.GetFloat();

			GiveNamedItem("weapon_hunter_claw");

			break;
		}

	case ZOMBIE_SPITTER:
		{
			m_iHealth = z_spitter_health.GetFloat();
			m_iMaxHealth = z_spitter_health.GetFloat();

			GiveNamedItem("weapon_spitter_claw");

			break;
		}

	case ZOMBIE_JOCKEY:
		{
			m_iHealth = z_jockey_health.GetFloat();
			m_iMaxHealth = z_jockey_health.GetFloat();

			GiveNamedItem("weapon_jockey_claw");

			break;
		}

	case ZOMBIE_CHARGER:
		{
			m_iHealth = z_charger_health.GetFloat();
			m_iMaxHealth = z_charger_health.GetFloat();

			GiveNamedItem("weapon_charger_claw");

			break;
		}

	default:
		{
			Assert( false );
			break;
		}
	}

	// Preserve our current health if we're moving closer to the survivors
	if ( m_bBeingRelocated && m_iRelocatedHealth > 0 )
	{
		m_iHealth = m_iRelocatedHealth;
	}

	// bots tell the director after they have classified themselves as special types
	TheDirector->OnZombieAdded( this );
	
	if ( GetClass() == ZOMBIE_TANK )
	{
		// don't yell - the Tank may be spawning idle...
		//Vocalize( "HulkZombie.Yell" );
		m_vocalizeTimer.Start( 2.0f );
	}

	}, this, newClass );
}


//--------------------------------------------------------------------------------------------------------
/**
 * NOTE: This is the *only* place m_survivorCharacter can be assigned to a valid character
 */
void CTerrorPlayer::SetCharacter( SurvivorCharacterType character )
{
	Assert( IsOnASurvivorTeam() );
	Assert( character < INVALID_SURVIVOR_CHARACTER );

	if ( IsOnASurvivorTeam() )
	{
		// if we're changing characters, clear us from the nav mesh first
		if ( m_survivorCharacter != INVALID_SURVIVOR_CHARACTER )
		{
			ClearLastKnownArea();
		}

		m_survivorCharacter = character;
		UTIL_LogPrintf( "(SKIN) SetCharacter: Survivor %s chose character %s(%d) from model %s\n",
						GetPlayerName(), SurvivorCharacterName( m_survivorCharacter ), m_survivorCharacter.Get(), STRING( GetModelName() ) );

		if ( m_survivorCharacter < NUM_SURVIVOR_CHARACTERS )
		{
			Assert( GetTeamNumber() == TEAM_SURVIVOR );
		}

		if ( m_survivorCharacter >= NUM_SURVIVOR_CHARACTERS && m_survivorCharacter < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
		{
			Assert( GetTeamNumber() == TEAM_L4D1_SURVIVOR );
		}

		// set SurvivorBot names
		if ( IsFakeClient() )
		{
			engine->SetFakeClientConVarValue( edict(), "name", SurvivorCharacterDisplayName( m_survivorCharacter ) );
		}
	}
	else
	{
		m_survivorCharacter = INVALID_SURVIVOR_CHARACTER;
	}

	CBaseCombatWeapon *weapon = GetActiveWeapon();
	if ( weapon )
	{
		weapon->SetViewModel();
		weapon->SetModel( weapon->GetViewModel() );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CullZombie( void )
{
	TheDirector->OnZombieRemoved( this );

	m_didAbort = true;
	m_surpressDeathMessage = true;
	m_iHealth = 0;
	Event_Killed( CTakeDamageInfo( this, this, 0, DMG_NEVERGIB ) );
	Event_Dying();
	State_Transition( STATE_OBSERVER_MODE );
}


//--------------------------------------------------------------------------------------------------------------
class ReplacementPZScan
{
public:
	ReplacementPZScan()
	{
		m_pz = NULL;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		// only want bots to replace
		if ( player->IsNetClient() )
			return true;

		// ghost bots are eligible
		if ( player->IsAlive() && !player->IsGhost() )
			return true;

		// wait for death anim to be finished
		if ( player->State_Get() == STATE_DEATH_ANIM )
			return true;

		m_pz = player;
		return false;	// found one, so go ahead and stop early
	}

	CTerrorPlayer *m_pz;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Give up this zombie and let a bot take over
 */
void CTerrorPlayer::AbortZombie( void )
{
	Vector origin = GetAbsOrigin();
	QAngle angles = GetAbsAngles();
	Vector velocity = GetAbsVelocity();
	ZombieClassType zombieClass = GetClass();

	int health = m_iHealth;
	bool isOnFire = IsOnFire();
	bool isGhost = IsGhost();

	if ( ZombieDebug.GetBool() )
	{
		Msg( "ABORTING: %s as %s\n", GetPlayerName(), ZombieClassName( zombieClass ) );
	}

	// kill me (to free up the class)
	CullZombie();

	if ( isGhost )
		return;

	ReplacementPZScan scan;
	ForEachTerrorPlayer( scan );
	CTerrorPlayer *replacement = scan.m_pz;
	if ( !replacement )
	{
		switch ( zombieClass )
		{
		case ZOMBIE_HUNTER:
			replacement = NextBotCreatePlayerBot< Hunter >( "Hunter" );
			break;
		case ZOMBIE_SMOKER:
			replacement = NextBotCreatePlayerBot< Smoker >( "Smoker" );
			break;
		case ZOMBIE_BOOMER:
			replacement = NextBotCreatePlayerBot< Boomer >( "Boomer" );
			break;
		case ZOMBIE_TANK:
			replacement = NextBotCreatePlayerBot< Tank >( "Tank" );
			break;
		}

		if ( replacement )
		{
			replacement->HandleCommand_JoinTeam( TEAM_ZOMBIE );
		}
	}

	if ( replacement )
	{
		// a replacement is available - spawn them in
		g_IsZombieSpawnMobRush = true;
		g_ZombieClass = zombieClass;

		// respawn the zombie
		replacement->State_Transition( STATE_ACTIVE );
		replacement->Spawn();

		// replacement should duck if we were
		replacement->m_Local.m_bDucked = m_Local.m_bDucked;
		replacement->m_Local.m_bDucking = m_Local.m_bDucking;
		if ( FBitSet( GetFlags(), FL_DUCKING ) )
		{
			replacement->AddFlag( FL_DUCKING );
			replacement->SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
		}
		else
		{
			replacement->SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
		}

		if ( isOnFire )
		{
			replacement->Ignite( 9999.0f, false );
		}
		replacement->m_iHealth = health;
		replacement->SetAbsOrigin( origin );
		replacement->SetAbsAngles( angles );
		replacement->SetAbsVelocity( velocity );

		if (ZombieDebug.GetBool())
		{
			DevMsg( "%s: REPLACED by %s as %s!\n",
				GetPlayerName(),
				replacement->GetPlayerName(),
				ZombieClassName( zombieClass ) );
		}
		
		return;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResetClassSpawnSystem( void )
{
	for( int c=0; c<NUM_ZOMBIE_CLASSES; ++c )
	{
		// "time since played class" is effectively 0 when we are created, or switch teams.
		// This gives everyone else preference over us the first time through.
		m_classTimestamp[ c ] = gpGlobals->curtime;
		m_classSpawnCount.Set( c, 0 );
	}
}


//--------------------------------------------------------------------------------------------------------
class CDumpTeamDesired
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		KeyValues *pAvatarInfo = TheDirector->PlayerAvatarGet( player->edict() );
		Msg( "%d: %s: team = '%s', avatar = '%s'\n",
			player->entindex(), player->GetPlayerName(),
			pAvatarInfo ? pAvatarInfo->GetString( "team" ) : "<null>",
			pAvatarInfo ? pAvatarInfo->GetString( "avatar" ) : "<null>" );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( dump_avatar_info, "Print out avatar info of each plaeyr" )
{
	CDumpTeamDesired dump;
	ForEachTerrorPlayer( dump );
}

//--------------------------------------------------------------------------------------------------------
class DumpData
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		if (player->GetTeamNumber() == TEAM_ZOMBIE && !player->IsBot())
		{
			DevMsg( "%s:\n", player->GetPlayerName() );
			DevMsg( "  Dead wait time = %3.2f / %3.2f / %3.2f \n", 
							player->GetMinDeadDuration(),
							player->GetAverageDeadDuration(),
							player->GetMaxDeadDuration() );
							
			for( int c=0; c<NUM_ZOMBIE_CLASSES; ++c )
			{
				DevMsg( "  %d: %s\n", player->GetClassSpawnCount( (ZombieClassType)c ), ZombieClassName( (ZombieClassType)c ) );
			}
			DevMsg( "\n" );
		}
		
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
CON_COMMAND( dump_pz_data, "Dump PZ data" )
{
	DumpData dump;
	ForEachTerrorPlayer( dump );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CON_COMMAND( go_away_from_keyboard, "Go away from the keyboard so a bot will take over." )
{
	CBasePlayer *player = UTIL_GetCommandClient();
	if ( player && ToTerrorPlayer( player ) )
	{
		ToTerrorPlayer( player )->Input_GoAwayFromKeyboard();
	}
}


//--------------------------------------------------------------------------------------------------------
Vector CTerrorPlayer::Weapon_ShootPosition()
{
	return Named::CBaseCombatCharacter_Weapon_ShootPosition.Invoke( [&]() -> Vector
	{
	if ( GetActiveWeapon() )
		return GetActiveWeapon()->ShootPosition();

	return BaseClass::Weapon_ShootPosition();
	}, this );
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetSpottedSpawnID( ZombieClassType zombieClass ) const
{
	return m_vocalizer->GetLastSpottedSpawnID( zombieClass );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnAwardEarned( AwardType type, CBaseEntity *subject )
{
	m_checkpointAwardCounts.Set( type, m_checkpointAwardCounts[type] + 1 );
	CTerrorPlayer *subjectChar = ToTerrorPlayer( subject );

	IGameEvent *event = gameeventmanager->CreateEvent( "award_earned" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetInt("entityid", entindex() );
		if ( subject )
		{
			event->SetInt("subjectentid", subject->entindex() );
		}
		event->SetInt("award", type );

		gameeventmanager->FireEvent( event );
	}

	if ( TerrorAward::GetCategoryFromType( type ) == AWARD_CATEGORY_FAULT )
	{
		// We may have Responses tied to getting faults.
		char modifiers[256] = "";
		const char *faultResponseName = TerrorAward::GetResponseNameFromType( type );
		V_strncat( modifiers, "FaultName:", sizeof( modifiers ) );
		V_strncat( modifiers, faultResponseName, sizeof( modifiers ) );

		if ( subjectChar )
		{
			V_strncat( modifiers, ",Subject:", sizeof( modifiers ) );
			V_strncat( modifiers, SurvivorCharacterName( subjectChar->GetCharacter() ), sizeof( modifiers ) );
		}

		SpeakIfAllowed( "Fault", SPEECH_PRIORITY_NORMAL, modifiers );
	}

	if ( TerrorAward::GetCategoryFromType( type ) == AWARD_CATEGORY_HONOR )
	{
		// We may have Responses tied to getting honors.
		char modifiers[256] = "";
		const char *faultResponseName = TerrorAward::GetResponseNameFromType( type );
		V_strncat( modifiers, "AwardName:", sizeof( modifiers ) );
		V_strncat( modifiers, faultResponseName, sizeof( modifiers ) );
		
		if ( subjectChar )
		{
			V_strncat( modifiers, ",Subject:", sizeof( modifiers ) );
			V_strncat( modifiers, SurvivorCharacterName( subjectChar->GetCharacter() ), sizeof( modifiers ) );
		}

		SpeakIfAllowed( "Award", SPEECH_PRIORITY_NORMAL, modifiers );
	}

	if ( subjectChar )
	{
		// for certain awards, print a chat message to all players about them
		switch ( type )
		{
		case AWARD_HELPING_HAND:
		case AWARD_SAVIOR:
		case AWARD_REVIVE_FRIEND:
			{
				HitAnnouncement announcement( L4D_AWARD_SAVED, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		case AWARD_SHARING:
			{
				HitAnnouncement announcement( L4D_AWARD_SHARED, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		case AWARD_SHARING_ADRENALINE:
			{
				HitAnnouncement announcement( L4D_AWARD_SHARED_ADRENALINE, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		case AWARD_PROTECTOR:
			{
				HitAnnouncement announcement( L4D_AWARD_PROTECTED, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		case AWARD_RESCUER:
			{
				HitAnnouncement announcement( L4D_AWARD_RESCUED, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		case AWARD_MEDIC:
			{
				HitAnnouncement announcement( L4D_AWARD_MEDIC, this, subjectChar );
				ForEachTerrorPlayer( announcement );
			}
			break;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnAwardLost( AwardType type )
{
	// A new style of award is tiered in its awarding.  So you get level 1 right away, but can then get level 2
	// for doing something further.  So level 2 will need to remove a level 1 so it doesn't look like you did both.
	m_checkpointAwardCounts.Set( type, m_checkpointAwardCounts[type] - 1 );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ScoreKilledZombie( ZombieClassType type )
{
	m_checkpointZombieKills.Set( type, m_checkpointZombieKills[type] + 1 );

	if ( IsIncapacitated() )
	{
		++m_killsWhileIncapacitated;
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeavingCheckpoint( void )
{
	if ( m_hasDoneOnLeavingCheckpoint )
		return;// inited on spawn, and NOT transfered across levels

	AWARD_LOG( 2, UTIL_VarArgs("%s(%d) Reseting checkpoint data OnLeavingCheckpoint.\n", GetPlayerName(), GetUserID() ) );

	m_hasDoneOnLeavingCheckpoint = true;

	if ( m_spawnArea && m_spawnArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
	{
		if ( TheDirector->GetMapNumber() > 0 )
		{
			// left the checkpoint area
			GetMusic()->OnLeaveCheckpoint();

			SpeakIfAllowed( "SurvivorLeavingInitialCheckpoint", SPEECH_PRIORITY_NORMAL );
		}
		else
		{
			// left the mission start area
			GetMusic()->OnLeaveMissionStartArea();

			SpeakIfAllowed( "SurvivorLeavingCheckpoint", SPEECH_PRIORITY_NORMAL );
		}		
	}
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WasSpawnedAtCheckpoint( void ) const
{
	if ( m_spawnArea && m_spawnArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
	{
		if ( m_missionIDSpawnedOn == TheDirector->GetMissionRunID() )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Yes, was spawned at checkpoint this map.\n", GetPlayerName(), GetUserID() ) );
			return true;
		}
		else
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Didn't play whole map because he hasn't spawned this mission.  %d vs Director's %d\n", GetPlayerName(), GetUserID(), m_missionIDSpawnedOn, TheDirector->GetMissionRunID() ) );
			return false;
		}
	}

	if ( m_spawnArea == NULL )
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Didn't play whole map because he has no spawn area.\n", GetPlayerName(), GetUserID() ) );
	else
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Didn't play whole map because he didn't spawn in a start spot.  Area %d.\n", GetPlayerName(), GetUserID(), m_spawnArea->GetID() ) );

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WasSpawnedThisMission( void ) const
{
	if ( m_missionIDSpawnedOn == TheDirector->GetMissionRunID() )
		return true;

	return false;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::HandleAnimEvent( animevent_t *pEvent )
{
	if ( (pEvent->type & AE_TYPE_NEWEVENTSYSTEM) && (pEvent->type & AE_TYPE_SERVER) )
	{
		if ( pEvent->type & AE_TYPE_WEAPON )
		{
			Weapon_HandleAnimEvent( pEvent );
			return;
		}
		else
		{
			if( pEvent->event == AE_TUG_INCAP && m_tugTarget.Get() )
			{
				m_tugTarget->OnTugged( this );
				return;
			}

			// Silenced a warning - this is only used on the client
			if ( pEvent->event == AE_HIDE_WEAPON )
			{
				return;
			}

			if ( pEvent->event == AE_CHARGER_POUND_IMPACT )
			{
				CBaseEntity *pVictim = GetPummelVictim();
				if( pVictim )
				{
					EmitSound( "ChargerZombie.Pummel" );
					float flDamage = z_charger_pound_dmg.GetFloat();

					switch( GetDifficulty() )
					{
					case DIFFICULTY_EASY:
						flDamage *= 0.5f;
						break;
					case DIFFICULTY_HARD:
						flDamage *= 1.5f;
						break;
					case DIFFICULTY_IMPOSSIBLE:
						flDamage *= 2.0f;
						break;
					}

					CTakeDamageInfo damage( this, this, z_charger_pound_dmg.GetFloat(), DMG_CLUB );
					pVictim->TakeDamage( damage );

					CTerrorPlayer *pVictimPlayer = ToTerrorPlayer( pVictim );
					if( pVictimPlayer != NULL )
					{
						pVictimPlayer->SpeakIfAllowed( "chargerpound", SPEECH_PRIORITY_NORMAL );
					}
				}

				UTIL_ScreenShake( GetAbsOrigin(), 2.5, 75, 1.0, 72.0f, SHAKE_START );

				return;
			}

			if( pEvent->event == AE_CHARGER_POUND_VOCALIZE )
			{
				EmitSound( "ChargerZombie.VocalizePummel" );
				return;
			}

			if( pEvent->event == AE_CHARGER_POUND_SOUND )
			{
				EmitSound( "ChargerZombie.Pummel" );
				return;
			}

			BaseClass::HandleAnimEvent( pEvent );
		}
	}

	BaseClass::HandleAnimEvent( pEvent );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ImpulseCommands( void )
{
	if ( IsGhost() )
	{
		if ( GetImpulse() == 100 )
		{
			if ( FlashlightIsOn() )
			{
				FlashlightTurnOff( PLAY_FLASHLIGHT_SOUND );
			}
			else
			{
				FlashlightTurnOn( PLAY_FLASHLIGHT_SOUND );
			}
		}
		ClearImpulse();
		return;
	}

	switch ( GetImpulse() )
	{
	case 100:
		if ( FlashlightIsOn() )
		{
			FlashlightTurnOff( PLAY_FLASHLIGHT_SOUND );
		}
		else
		{
			FlashlightTurnOn( PLAY_FLASHLIGHT_SOUND );
		}
		ClearImpulse();
		break;

	default:
		BaseClass::ImpulseCommands();
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CheatImpulseCommands( int iImpulse )
{
	switch( iImpulse )
	{
	case 101:
		{
			if ( sv_cheats->GetBool() )
			{
				extern int gEvilImpulse101;
				gEvilImpulse101 = true;

				GiveAmmo( 2500, AMMO_TYPE_PISTOL );
				GiveAmmo( 2500, AMMO_TYPE_PISTOL_MAGNUM );
				GiveAmmo( 2500, AMMO_TYPE_HUNTINGRIFLE );
				GiveAmmo( 2500, AMMO_TYPE_SNIPERRIFLE );
				GiveAmmo( 2500, AMMO_TYPE_ASSAULTRIFLE );
				GiveAmmo( 2500, AMMO_TYPE_SMG );
				GiveAmmo( 2500, AMMO_TYPE_SHOTGUN );
				GiveAmmo( 2500, AMMO_TYPE_AUTOSHOTGUN );
				GiveAmmo( 2500, AMMO_TYPE_GRENADELAUNCHER );

				gEvilImpulse101 = false;
			}
		}
		break;

	default:
		{
			BaseClass::CheatImpulseCommands( iImpulse );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetGrabTarget( const Vector &hangPos, const Vector &standPos, const Vector &fallPos, const Vector& hangSurfaceNormal, const Vector &landingPos, CBaseEntity *grabbedEntity, TerrorNavArea *area )
{
	m_hasHangPos = true;
	m_hangPos = hangPos;
	m_fallPos = fallPos;
	m_hangStandPos = standPos;
	m_hangNormal = hangSurfaceNormal;
	m_landingPos = landingPos;
	m_grabbedEntity = grabbedEntity;
	m_grabbedEntityOrigin = grabbedEntity->GetAbsOrigin();
	m_grabbedEntityAngles = grabbedEntity->GetAbsAngles();
	m_grabArea = area;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetHangNormal( const Vector &hangNormal )
{
	m_hangNormal = hangNormal;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ClearGrabTarget( void )
{
	if ( m_hasHangPos )
	{
		m_hasHangPos = false;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::HasGrabTarget( void ) const
{
	return m_hasHangPos;
}


//--------------------------------------------------------------------------------------------------------
const Vector &CTerrorPlayer::GetGrabTarget( void ) const
{
	return m_hangPos;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ResetLightingOrigin( void )
{
	CBaseEntity *lightOrigin = GetLightingOrigin();
	if ( lightOrigin && lightOrigin->ClassMatches( "info_hang_lighting" ) )
	{
		UTIL_Remove( lightOrigin );
	}

	SetLightingOrigin( NULL );
}


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_hang_lighting, CPointEntity );


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLedgeGrabbed( const Vector &input_airPos )
{
	auto runOriginal = [&]( const Vector &airPos ) -> void
	{
	if ( !IsAlive() || IsIncapacitated() || !IsOnASurvivorTeam() || !m_hasHangPos || !m_bEnableLedgeHang )
		return;

	ClearUseEntity();
	SetPushEntity( NULL );
	m_hasHangPos = false;
	m_isHangingFromLedge = true;
	ResetLightingOrigin();
	CBaseEntity *lightOrigin = CreateEntityByName( "info_hang_lighting" );
	lightOrigin->SetAbsOrigin( m_hangStandPos );
	SetLightingOrigin( lightOrigin );
	m_isFallingFromLedge = false;
	m_hangAirPos = airPos;
	SetMoveType( MOVETYPE_CUSTOM );
	m_hangTimer.Start();
	m_canLetGoOfLedge = false;


	StartLedgeHangGroundCheckTimer();
	//IncapLog( "%s grabs a ledge", this );

	const char *lastStandingPosStr = VecToString( m_lastStandingPos );
	const char *hangPosStr = VecToString( m_hangPos.Get() );
	const char *fallPosStr = VecToString( m_fallPos );
	const char *hangStandPosStr = VecToString( m_hangStandPos.Get() );
	const char *landingPosStr = VecToString( m_landingPos );
	UTIL_LogPrintf( "%s grabs a ledge - last standing at %s.  hang pos is %s.  fall pos is %s.  stand target is %s.  landing target is %s.  IsTongueVictim() == %d, IsBeingLunged() == %d\n",
		GetPlayerName(), lastStandingPosStr, hangPosStr, fallPosStr, hangStandPosStr, landingPosStr, IsTongueVictim(), IsBeingLunged() );

	StopRevivingSomeone( STOP_REVIVING_SOUND );
	m_isIncapacitated = true;
	
	m_preIncapacitatedHealth = GetHealth();
	m_preIncapacitatedHealthBuffer = GetHealthBuffer();
	SetHealth( SurvivorLedgeGrabHealth.GetInt() );
	m_incapacitatedDecayTimer.Start( INCAPACITATED_DECAY_INTERVAL );

	if ( GetActiveWeapon() )
	{
		GetActiveWeapon()->Holster();
	}

	if ( IsJockeyVictim() )
	{
		GetJockeyAttacker()->OnRideEnded();
	}

	if ( IsTongueVictim() )
	{
		GetTongueOwner()->ReleaseTongueVictim();
	}

	CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
	SpeakIfAllowed( "PlayerLedgeHangStart", SPEECH_PRIORITY_NORMAL );
	m_vocalizeTimer.Start( 5.0f );

	GetMusic()->OnLedgeHangTwoHands();

	// Increase our intensity if we're pushed or pulled off a ledge,
	// but not if we run off on our own.  Do NOT max-out our intensity,
	// as that shuts down the action.  If we are hit or fall, then
	// intensity will be pegged.
	if ( !m_pushedTimer.IsElapsed() || !m_pulledTimer.IsElapsed() )
	{
		GetIntensity()->Increase( Intensity::HIGH );
	}

	// Let the other survivors react
	char modifiers[256] = "";
	V_strncat( modifiers, "HangingCharacter:", sizeof( modifiers ) );
	V_strncat( modifiers, SurvivorCharacterName( GetCharacter() ), sizeof( modifiers ) );
	DispatchResponseToSurvivorsWithVisibility dispatcher( "SurvivorGrabbedLedge", modifiers, this );
	ForEachTerrorPlayer( dispatcher );

	CBaseCombatCharacter *pRecentPusher = GetRecentPusher();

	// Make an event, and include who to blame if anyone.
	IGameEvent *event = gameeventmanager->CreateEvent( "player_ledge_grab" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );

		if ( pRecentPusher && pRecentPusher->IsPlayer() )
			event->SetInt("causer", ToTerrorPlayer( pRecentPusher )->GetUserID() );
		else if ( GetRecentPullPlayer() )
			event->SetInt("causer", GetRecentPullPlayer()->GetUserID() );
		else if ( IsTongueVictim() )
			event->SetInt("causer", GetTongueOwner()->GetUserID() );

		gameeventmanager->FireEvent( event );
	}

	// Try to have someone come help me.
	ElectHeroicSurvivorBot();

	if( pRecentPusher != NULL && GetTeamNumber() == TEAM_SURVIVOR && pRecentPusher->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// Credit the infected team pusher for pushing me off.
		CTerrorPlayer *pPushingPlayer = ToTerrorPlayer( pRecentPusher );

		if( pPushingPlayer != NULL )
		{
			pPushingPlayer->AddSurvivorDamage( 50, false, GetCharacter() );
		}
	}

	// Try to have someone come help me.
	ElectHeroicSurvivorBot();
	};
	if ( Named::CTerrorPlayer_OnLedgeGrabbed.m_Listener )
	{
		Vector airPos = input_airPos;
		return Named::CTerrorPlayer_OnLedgeGrabbed.Invoke( [&]() { return runOriginal( airPos ); },
			this, airPos );
	}
	return runOriginal( input_airPos );
}

void CTerrorPlayer::UpdateLedgeHang()
{
	// If we're being helped up currently, don't try to auto-release
	if ( IsBeingRevived() )
		return;

	// Cast a box down from a foot out from our hang position, to see if there's something we can 
	// just drop down to.
	const float MinHeightAboveGround = 100.0f;
	Vector start = GetHangPosition() + GetHangNormal() * 12.0f;
	Vector end = start - Vector( 0, 0, MinHeightAboveGround );
	Vector mins( -2, -2, 0 );
	Vector maxs( 2, 2, 1.0f );

	trace_t trace;
	CTraceFilterNoNPCsOrPlayer traceFilter( this, COLLISION_GROUP_PLAYER_MOVEMENT );

	Ray_t ray;
	ray.Init( start, end, mins, maxs );

	enginetrace->TraceRay( ray, PlayerSolidMask(), &traceFilter, &trace );

	if ( trace.startsolid || ( trace.fraction < 1.0f && trace.plane.normal.z >= 0.7f ) )
	{
		//NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, 255, 0, 0, 10, 15.0f );

		SetHealth( m_preIncapacitatedHealth );
		SetHealthBuffer( m_preIncapacitatedHealthBuffer );

		GetMusic()->OnSavedFromLedgeHang();

		SetAbsOrigin( m_hangPos );

		IGameEvent *event = gameeventmanager->CreateEvent( "player_ledge_release" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		m_isIncapacitated = false;
		m_incapacitatedCause = NULL;
		m_incapacitatedTimer.Invalidate();

		m_isHangingFromLedge = false;
		ResetLightingOrigin();
		m_isFallingFromLedge = false;
		m_canLetGoOfLedge = false;
		SetMoveType( MOVETYPE_WALK );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we can use the given area 
 */
bool CTerrorPlayer::IsAreaTraversable( const CNavArea *baseArea ) const
{
	const TerrorNavArea *area = static_cast< const TerrorNavArea * >( baseArea );

	if ( area == NULL )
	{
		return false;
	}

	if ( IsOnASurvivorTeam() )
	{
		if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_TANK_ONLY ) )
		{
			return false;
		}
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY ) )
		{
			return IsA( ZOMBIE_TANK );
		}
	}

	return BaseClass::IsAreaTraversable( baseArea );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnSurvivalStart( void )
{
	m_bWasPresentAtSurvivalStart = true;

	GetMusic()->OnSurvivalStart();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFinaleStart( void )
{
	if ( IsGhost() )
	{
		if ( m_ghostSpawnClockMaxDelay > 2 )
		{
			m_ghostSpawnClockMaxDelay = 2;
			m_ghostSpawnClockCurrentDelay = 2;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFinaleEscapeVehicleReady( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFinaleEscapeStart( void )
{
	if ( IsAlive() )
	{
		if ( GetTeamNumber() == TEAM_SURVIVOR )
		{
			DispatchResponseToSurvivors dispatcher( "FinalVehicleSpotted" );
			ForEachSurvivor( dispatcher );
		}
	}

}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnMissionWon( void )
{
	GetMusic()->OnMissionWon();
	UpdateMissionStats();

#ifdef _DEMO
	if ( !CTerrorGameRules::GetMissionNextMap() )
	{
		LockPlayerInPlace();  
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnMissionLost( void )
{
	GetMusic()->OnMissionLost();
	// spawn x 2 hack
	m_missionStartMusicPlayed = false;

	if ( IsA( ZOMBIE_TANK ) && IsAlive() && (GetFlags() & FL_ONGROUND) != 0 )
	{
		MDLCACHE_CRITICAL_SECTION();

		PlayerCollector tanks( TEAM_ZOMBIE, PlayerCollector::ALIVE, ZOMBIE_TANK );
		ForEachTerrorPlayer( tanks );
		if ( tanks.m_playerVector.Count() > 1 )
		{
			if ( tanks.m_playerVector[0]->GetMainActivity() == ACT_TERROR_HULK_VICTORY || tanks.m_playerVector[1]->GetMainActivity() == ACT_TERROR_HULK_VICTORY )
			{
				DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 3 );
			}
			else
			{
				DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 2 );
			}
		}
		else
		{
			DoAnimationEvent( PLAYERANIMEVENT_TANK_RAGE, 2 );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnMissionAborted( void )
{
	ThePlayerReporter->OnMissionAborted( this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetWantsToPlay( bool wantsToPlay )
{
	m_wantsToPlay = wantsToPlay;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::WantsToPlay( void ) const
{
	return m_wantsToPlay;
}


//-----------------------------------------------------------------------------
void CTerrorPlayer::UpdateSurvivalRecordTime( float flTime )
{
	// Only update the best if this time is better
	m_flSurvivalRecordTime = MAX( m_flSurvivalRecordTime, flTime );

	// Calculate the highest medal earned
	if ( TerrorGameRules() )
	{
		m_nSurvivalTopMedal = TerrorGameRules()->GetSurvivalMedalForTime( m_flSurvivalRecordTime );
	}
}

//-----------------------------------------------------------------------------
void CTerrorPlayer::OnKnockedDown( KnockdownReasonType reason )
{
	return Named::CTerrorPlayer_OnKnockedDown.Invoke( [&]() -> void
	{
	m_knockdownTimer.Start();
	m_knockdownReason = reason;

	// Let go of our mounted gun etc
	ClearUseEntity();
	SetPushEntity( NULL );

	if ( reason == KNOCKDOWN_TANK_ROCK )
	{
		DoAnimationEvent( PLAYERANIMEVENT_TANKPUNCHED );
	}

	if ( reason != KNOCKDOWN_POUNCE && reason != KNOCKDOWN_CHARGER_IMPACT )
	{
		SetAbsVelocity( vec3_origin );
	}

	if ( reason == KNOCKDOWN_TANK_ROCK || reason == KNOCKDOWN_CHARGER_IMPACT )
	{
		SetPunchAngle( ROLL, SurvivorKnockdownRoll.GetFloat() );
	}
	}, this, reason );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnFirstSpawnForMission( void )
{
	MEM_ALLOC_CREDIT();
	// We need to reset everything that has persistance for a mission, even over multiple lives (from dead-rescue)
	IGameEvent *event = gameeventmanager->CreateEvent( "player_first_spawn" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetString( "map_name", STRING( gpGlobals->mapname ) );
		event->SetBool( "isbot", IsBot() );
		gameeventmanager->FireEvent( event );
	}

	for( int typeIndex = 0; typeIndex < AWARD_TYPE_COUNT; typeIndex++ )
	{
		m_missionAwardCounts.Set( typeIndex, 0 );
	}

	for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
	{
		m_missionZombieKills.Set( typeIndex, 0 );
	}

	// In co-op mode, checkpoint stats should only be reset for each round
	if ( !CTerrorGameRules::IsVersusMode() )
	{
		ResetCheckpointStats();
	}

	// Clear out any stored inventory
	if ( !CTerrorGameRules::IsSurvivalMode() )
	{
		m_iLastPrimaryWeaponID = WEAPON_NONE;
		m_iLastSecondaryWeaponID = WEAPON_PISTOL;
	}
	m_nLastPrimaryWeaponAmmo = 0;
	m_bLastHadElites = false;
	m_hasUsedFlashlight = false;

	AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Spawn- Resetting TerrorPlayer data on FirstSpawnForMission.\n", GetPlayerName(), GetUserID() ) );
	ThePlayerReporter->OnFirstSpawnForMission( this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnGameOver( void )
{
	// We are leaving the game, or the game is leaving us.  Tell our persistent stat tracker to tally the game.
	ThePlayerReporter->OnGameOver( this );
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanRecoverCurrentDrowningDamage( void ) const
{
	// Normally, all drowning damage can be recovered when you resurface.  But we don't want to recover the drowning damage
	// we are receiving right now if we are incap, because we have all this fake incap health.  Could heal to 300.
	if ( IsIncapacitated() )
		return false;

	return BaseClass::CanRecoverCurrentDrowningDamage();
}

#define INTRO_HIDEHUD_BITS ( HIDEHUD_WEAPONSELECTION | HIDEHUD_FLASHLIGHT | HIDEHUD_HEALTH | \
	HIDEHUD_PLAYERDEAD | HIDEHUD_NEEDSUIT | HIDEHUD_MISCSTATUS | HIDEHUD_CROSSHAIR | HIDEHUD_VEHICLE_CROSSHAIR | HIDEHUD_INVEHICLE )

//--------------------------------------------------------------------------------------------------------
// Force a player to match the position and orientation of this position entity.
// The relative order of the SetParent and Teleport calls must not be changed or this won't work.
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetPlayerPositionEntity( CSurvivorPosition *entity )
{
	// Clear the player's current position entity
	CBaseEntity *pPositionEntity = m_positionEntity.Get();
	CSurvivorPosition *position = dynamic_cast< CSurvivorPosition* >( pPositionEntity );
	if ( position )
	{
		position->SetPlayer( NULL );
	}

	// Clear out any move parent before Teleporting
	SetParent( NULL );

	if ( entity )
	{
		// Snap once first, since SetParent uses your current offset as what to maintain.
		Teleport( &entity->GetAbsOrigin(), &vec3_angle, &vec3_origin );
		EnableControl( false );

		SetParent( entity );
		entity->SetPlayer( this );

		// Hide our hud
		m_Local.m_iHideHUD |= INTRO_HIDEHUD_BITS;

		m_bSurvivorPositionHidingWeapons = entity->ShouldHideWeapons();
	}
	else
	{
		EnableControl( true );
		if ( pPositionEntity )
		{
			Teleport( &pPositionEntity->GetAbsOrigin(), &pPositionEntity->GetAbsAngles(), &vec3_origin );
		}

		// Show our hud
		m_Local.m_iHideHUD &= ~INTRO_HIDEHUD_BITS;

		m_bSurvivorPositionHidingWeapons = false;
	}

	m_positionEntity = entity;// Lets other code know we are controlled by something so they can't move us
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AddSurvivorDamage( int amount, bool isAssist, SurvivorCharacterType survivor )
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	// cap the damage so we don't give credit for 20,000+ damages coming from kill triggers
	amount = MIN( amount, z_max_survivor_damage.GetInt() );

	switch( GetClass() )
	{
	case ZOMBIE_TANK:
		IncrementPZTankDamage( amount );
		break;
	case ZOMBIE_HUNTER:
		IncrementPZHunterDamage( amount );
		break;
	case ZOMBIE_SMOKER:
		IncrementPZSmokerDamage( amount );
		break;
	case ZOMBIE_BOOMER:
		IncrementPZBoomerDamage( amount );
		break;
	case ZOMBIE_JOCKEY:
		IncrementPZJockeyDamage( amount );
		break;
	case ZOMBIE_SPITTER:
		IncrementPZSpitterDamage( amount );
		break;
	case ZOMBIE_CHARGER:
		IncrementPZChargerDamage( amount );
		break;
	}

	// track PZ damage per zombie class
	if ( TerrorGameRules() && CTerrorGameRules::HasPlayerControlledZombies() )
	{
		TerrorGameRules()->TrackPlayerZombieDamage( this, amount, isAssist );
	}

	m_checkpointSurvivorDamage += amount;
	m_missionSurvivorDamage += amount;
	m_tankTickets += amount;

	if ( survivor >= 0 && survivor < NUM_SURVIVOR_CHARACTERS )
	{
		if ( isAssist )
		{
			m_currentStats[survivor].assistDamage += amount;
			m_currentStats[NUM_SURVIVOR_CHARACTERS].assistDamage += amount;
		}
		else
		{
			m_currentStats[survivor].directDamage += amount;
			m_currentStats[NUM_SURVIVOR_CHARACTERS].directDamage += amount;
		}
	}
}

void CTerrorPlayer::ResetSurvivorDamage()
{
	m_checkpointSurvivorDamage = 0;
	m_missionSurvivorDamage = 0;
	m_tankTickets = 0;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Get current flow distance
 */
float CTerrorPlayer::GetFlowDistance( TerrorNavArea::FlowType type ) const
{
	TerrorNavArea *area = static_cast< TerrorNavArea * >( GetLastKnownArea() );
	if ( area )
	{
		return area->GetFlowDistance( type );
	}
	
	return INVALID_FLOW;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetTimeSinceInjured( void ) const
{
	// If we are getting hurt right now, we may still want to know how long since we were hurt before that.
	// For example, in death, this timer has already been set to the killing damage, but we need to know how long since previously hurt.
	// TODO: Revisit this unexpected side effect evilness (MSB)

	if ( !m_lastInjuredTimer.HasStarted() )
		return gpGlobals->curtime;// if we were never injured, give the time since the beginning of time

	if ( m_lastInjuredTimer.GetElapsedTime() <= 0 )
		return gpGlobals->curtime - m_previousInjuredTime;

	return m_lastInjuredTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
/**
 * Return duration since last attacked by the enemy
 */
float CTerrorPlayer::GetTimeSinceAttackedByEnemy( void ) const
{
	return m_lastInjuredByEnemyTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetTimeSinceLastFiredWeapon( void ) const
{
	// Likewise, if we are shooting right now and ask for time since last fired, we mean time to the one before right now.

	if ( !m_lastFiredWeaponTimer.HasStarted() )
		return gpGlobals->curtime;// if we have never fired, give the time since the beginning of time

	if ( m_lastFiredWeaponTimer.GetElapsedTime() <= 0 )// <=, because a shot fired right now is recorded as being a bit in to the future.  Dunno why, but put breakpoint where this timer is started, and in something that listens for hit events, like HeadshotAward and you'll see.
		return gpGlobals->curtime - m_previousFiredWeaponTime;

	return m_lastFiredWeaponTimer.GetElapsedTime();
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsStill( StillnessType type ) const
{
	if ( type == MOVEMENT_ONLY )
		return m_stillMovementTimer.HasStarted();

	return m_stillMovementTimer.HasStarted() && m_stillVisionTimer.HasStarted();
}

//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetStillTime( StillnessType type ) const
{
	// The elapsed timer of an IntervalTimer that is not started is Forever.
	// Movement Invalidates these timers, instead of constantly starting them.
	// So need to check IsStill first, then we can look at the times they say.
	if ( !IsStill( type ) )
		return 0;

	if ( type == MOVEMENT_ONLY )
		return m_stillMovementTimer.GetElapsedTime();

	return MIN( m_stillMovementTimer.GetElapsedTime(), m_stillVisionTimer.GetElapsedTime() );
}

//--------------------------------------------------------------------------------------------------------
/**
 * A voice packet from this client was recieved by the server
 */
void CTerrorPlayer::OnVoiceTransmit( void )
{
	return Named::CTerrorPlayer_OnVoiceTransmit.Invoke( [&]() -> void
	{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( m_vocalizeTimer.IsElapsed() && IsAlive() && !IsGhost() )
		{
			CTeam *zombieTeam = g_Teams[ TEAM_ZOMBIE ];

			CPASFilter filter( WorldSpaceCenter() );
			filter.RemoveRecipientsByTeam( zombieTeam );

			switch ( GetClass() )
			{
			case ZOMBIE_JOCKEY:
				EmitSound( filter, entindex(), "JockeyZombie.Voice" );
				break;
			case ZOMBIE_SPITTER:
				EmitSound( filter, entindex(), "SpitterZombie.Voice" );
				break;
			case ZOMBIE_HUNTER:
				EmitSound( filter, entindex(), "HunterZombie.Voice" );
				break;
			case ZOMBIE_CHARGER:
				EmitSound( filter, entindex(), "ChargerZombie.Voice" );
				break;
			case ZOMBIE_SMOKER:
				EmitSound( filter, entindex(), "SmokerZombie.Voice" );
				break;
			case ZOMBIE_BOOMER:
				EmitSound( filter, entindex(), "BoomerZombie.Voice" );
				break;
			case ZOMBIE_TANK:
				EmitSound( filter, entindex(), "HulkZombie.Voice" );
				break;
			}

			m_vocalizeTimer.Start( 2.0f );
		}

		return;
	}

	CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
	const float postVoiceSilence = 1.0f;
	if ( m_vocalizeTimer.GetRemainingTime() < postVoiceSilence )
	{
		m_vocalizeTimer.Start( postVoiceSilence );
	}
	}, this );
}

//--------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *CTerrorPlayer::GetRecentPusher( void ) const
{
	if ( !m_pushedTimer.IsElapsed() &&  m_pusher.Get() )
	{
		return m_pusher.Get();
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTerrorPlayer::GetRecentPullPlayer( void ) const
{
	if ( !m_pulledTimer.IsElapsed() &&  m_recentPullingPlayer.Get() )
	{
		return m_recentPullingPlayer.Get();
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
/**
* Returns the person responsible for us moving right now.  Like the smoker tongueing us, the hunter lunging us, etc.
* Returns NULL if we are under our own power.
*/
CBaseCombatCharacter *CTerrorPlayer::GetOtherResponsibleForMovement( void ) const
{
	// Tongue on us right now
	if ( IsTongueVictim() )
		return GetTongueOwner();

	// Tongue on us really recently
	if ( GetRecentPullPlayer() )
		return GetRecentPullPlayer();

	// Pushed by lunge really recently (or now)
	if ( GetRecentPusher() )
		return GetRecentPusher();

	// Either on liftoff or landing, we blame this guy for making us fly
	if ( m_airTravelTimer.HasStarted() && !m_airTravelTimer.IsElapsed() )
		return m_airTravelPlayer.Get();

	// In the air for reals, with a valid launching person to blame
	if ( m_airTravelPlayer.Get() && GetGroundEntity() == NULL )
		return m_airTravelPlayer.Get();

	// Nope, we have nobody to blame.
	return NULL;
}

//--------------------------------------------------------------------------------------------------------
// Someone is taking responsibility for us flying through the air
void CTerrorPlayer::SetResponsibleForAirMovement( CBaseCombatCharacter *other )	
{
	// This is caled on both take off and landing to make the launcher to blame for one last second.
	// The person will get cleared by the landing code realizing that we are on the ground and the landing grace period has expired.
	m_airTravelPlayer = other;
	if ( other )
		m_airTravelTimer.Start(1.0f);
	else
		m_airTravelTimer.Invalidate();
}

//--------------------------------------------------------------------------------------------------------
/**
 * Add given area to this Survivor's active area set
 */
void CTerrorPlayer::AddToActiveSet( TerrorNavArea *area )
{
	if ( area && !area->IsInActiveSet( GetCharacter() ) )
	{
		// new to the active area set
		area->OnEnterActiveSet( GetCharacter() );

		m_activeSet.AddToTail( area );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPreThinkObserverMode( void )
{
	if ( ( m_afButtonPressed & IN_ZOOM ) != 0 )
	{
		// Switch spectator targets
		CTerrorPlayer *target = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
		if ( target && target != GetObserverTarget() )
		{
			SetObserverTarget( target );
		}
	}

	// Clear out anim state
	if ( GetModelPtr() )
	{
		GetPlayerAnimState()->StopAllGestures();
		GetPlayerAnimState()->ResetMainActivity();
		GetPlayerAnimState()->ClearAnimationState();

		for ( int i=0; i<GetNumAnimOverlays(); ++i )
		{
			CAnimationLayer *layer = GetAnimOverlay( i );
			layer->SetOrder( CBaseAnimatingOverlay::MAX_OVERLAYS );
			layer->m_nSequence = 0;
		}
	}

	// toggle into/out of death fall cameras
	CBaseEntity *targetDeathFallCamera = NULL;
	CBasePlayer *target = ToBasePlayer( GetObserverTarget() );
	if ( target )
	{
		CBaseEntity *viewEntity = target->GetViewEntity();
		if ( viewEntity != target && viewEntity != NULL && viewEntity->ClassMatches( "point_deathfall_camera" ) )
		{
			targetDeathFallCamera = viewEntity;
		}
	}

	CBaseEntity *deathFallCamera = GetViewEntity();
	if ( (deathFallCamera != this && deathFallCamera != NULL && deathFallCamera->ClassMatches( "point_deathfall_camera" )) == false )
	{
		deathFallCamera = NULL;
	}

	if ( deathFallCamera != targetDeathFallCamera )
	{
		// Clear out any old camera state
		ClearZoomOwner();
		SetFOV( this, 0 );
		SetViewEntity( NULL );

		if ( targetDeathFallCamera )
		{
			// Switch to the target's camera
			variant_t emptyVariant;
			targetDeathFallCamera->AcceptInput( "Enable", this, NULL, emptyVariant, 0 );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnZombieSpawned( CTerrorPlayer *spawningPlayer )
{
	if ( !spawningPlayer || !spawningPlayer->IsA( ZOMBIE_TANK ) )
		return;

	if ( IsAlive() && !IsGhost() )
		return;

	switch ( m_scrimmageType )
	{
	case SCRIMMAGE_SPHERE:
		UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle start\n", GetPlayerName() );
		ResizeScrimmageSphere();
		m_scrimmageStartTime = 0.0f; // prevent shrinking the sphere during the battle
		break;

	case SCRIMMAGE_LINE:
		{
			CTerrorPlayer *survivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
			if ( !survivor )
				return;

			float survivorFlow = survivor->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
			float lineOfScrimmageDistance = GetLineOfScrimmageDistance();
			float flow = survivorFlow + lineOfScrimmageDistance;
			if ( flow > m_lineOfScrimmageFlow )
			{
				UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle start\n", GetPlayerName() );
				UpdateLineOfScrimmage();
			}
			else
			{
				CTerrorPlayer *lowSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
				if ( !lowSurvivor )
					return;

				float lowSurvivorFlow = lowSurvivor->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
				float lineOfScrimmageDistance = GetLineOfScrimmageDistance();
				float flow = lowSurvivorFlow - lineOfScrimmageDistance;
				if ( flow < m_rearLineOfScrimmageFlow )
				{
					UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle start\n", GetPlayerName() );
					UpdateLineOfScrimmage();
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnZombieDied( CTerrorPlayer *dyingPlayer )
{
	if ( !dyingPlayer || !dyingPlayer->IsA( ZOMBIE_TANK ) )
		return;

	if ( IsAlive() && !IsGhost() )
		return;

	switch ( m_scrimmageType )
	{
	case SCRIMMAGE_SPHERE:
		UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle end\n", GetPlayerName() );
		ResizeScrimmageSphere();
		m_scrimmageStartTime = gpGlobals->curtime - ZombieScrimmageCreepDelay.GetFloat(); // allow shrinking the sphere immediately after the battle
		break;

	case SCRIMMAGE_LINE:
		{
			CTerrorPlayer *highSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
			if ( !highSurvivor )
				return;

			float highSurvivorFlow = highSurvivor->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
			float lineOfScrimmageDistance = GetLineOfScrimmageDistance();
			float flow = highSurvivorFlow + lineOfScrimmageDistance;
			if ( flow < m_lineOfScrimmageFlow )
			{
				UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle end\n", GetPlayerName() );
				UpdateLineOfScrimmage();
			}
			else
			{
				CTerrorPlayer *lowSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
				if ( !lowSurvivor )
					return;

				float lowSurvivorFlow = lowSurvivor->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
				float lineOfScrimmageDistance = GetLineOfScrimmageDistance();
				float flow = lowSurvivorFlow - lineOfScrimmageDistance;
				if ( flow > m_rearLineOfScrimmageFlow )
				{
					UTIL_LogPrintf( "%s is updating line of scrimmage at tank battle end\n", GetPlayerName() );
					UpdateLineOfScrimmage();
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/*
class InvalidAreaCollector
{
	CTerrorPlayer *m_survivor;
	float m_minRange;
public:
	CUtlVector< CNavArea * > m_areas;

	InvalidAreaCollector()
	{
		m_minRange = ZombieSpawnSafetyRange.GetFloat();
	}

	bool operator()( CNavArea *area )
	{
		Vector pos = area->GetCenter();

		// In case we're in an invalid area, or off the mesh, use absolute distance as a safeguard
		if ( (m_survivor->GetAbsOrigin() - pos).AsVector2D().IsLengthGreaterThan( m_minRange ) )
		{
			return true;
		}

		// Allow very high/low ghosts to still spawn in
		if ( fabs( m_survivor->GetAbsOrigin().z - pos.z ) > m_minRange * 2.0f )
		{
			return true;
		}

		ShortestPathCost cost;
		float distance = NavAreaTravelDistance( m_survivor->GetLastKnownArea(), area, cost );
		if ( distance < ZombieGhostTravelDistance.GetFloat() )
		{
			if ( m_areas.Find( area ) == m_areas.InvalidIndex() )
			{
				m_areas.AddToTail( area );
			}

			return true;
		}

		return true;
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		if ( survivor->GetTeamNumber() != TEAM_SURVIVOR || !survivor->IsAlive() )
			return true;

		Vector bounds( m_minRange, m_minRange, m_minRange * 2 );
		Extent e = { survivor->GetAbsOrigin() - bounds, survivor->GetAbsOrigin() + bounds };

		m_survivor = survivor;
		TheNavMesh->ForAllAreasOverlappingExtent( *this, e );
		return true;
	}
};
*/


//--------------------------------------------------------------------------------------------------------
class GhostProximityScan
{
	CTerrorPlayer *m_ghost;
	bool m_tooClose;
	float m_minRange;

public:
	GhostProximityScan( CTerrorPlayer *ghost )
	{
		m_ghost = ghost;
		m_tooClose = false;
		if ( TheDirector->IsFinale() &&
			!TheDirector->GetScriptedEventManager()->IsCustomPanicFinale() &&
			!TheDirector->GetScriptedEventManager()->IsGauntletFinale() &&
			!TheDirector->GetScriptedEventManager()->IsScavengeFinale() )
		{
			// If we have an override value, use that
			m_minRange = ZombieFinaleSpawnSafetyRangeOverride.GetFloat() > 0.f ? ZombieFinaleSpawnSafetyRangeOverride.GetFloat() : ZombieFinaleSpawnSafetyRange.GetFloat();
		}
		else
		{
			m_minRange = ZombieSpawnSafetyRange.GetFloat();
		}
	}

	bool TooClose( void ) const
	{
		return m_tooClose;
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		if ( !survivor->IsOnASurvivorTeam() || !survivor->IsAlive() )
			return true;

		// bonus for vertical distance
		float rangeAdjust = fabs( survivor->GetAbsOrigin().z - m_ghost->GetAbsOrigin().z );

		// In case we're in an invalid area, or off the mesh, use absolute distance as a safeguard
		if ( (survivor->GetAbsOrigin() - m_ghost->GetAbsOrigin()).AsVector2D().IsLengthGreaterThan( m_minRange - rangeAdjust ) )
		{
			return true;
		}

		// Allow very high/low ghosts to still spawn in
		if ( fabs( survivor->GetAbsOrigin().z - m_ghost->GetAbsOrigin().z ) > (m_minRange - rangeAdjust) * 2.0f )
		{
			return true;
		}

		ShortestPathCost cost;
		float distance = NavAreaTravelDistance( survivor->GetLastKnownArea(), m_ghost->GetLastKnownArea(), cost );


		// now see if anyone is too close.		
		if ( distance < ZombieGhostTravelDistance.GetFloat() )
		{
			m_tooClose = true;
			return false;	// stop processing once we have a survivor in range
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
int GhostPreferenceSort( CTerrorPlayer * const *p1, CTerrorPlayer * const *p2 )
{
	// Humans get preference over bots
	if ( (*p1)->IsNetClient() != (*p2)->IsNetClient() )
	{
		return (*p2)->IsNetClient();
	}

	return ( (*p1)->GetTimeSinceWasClass( (*p1)->GetDesiredClassForSpawn() ) < (*p2)->GetTimeSinceWasClass( (*p2)->GetDesiredClassForSpawn() ) );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::BecomeGhost( bool ignoreDeadTime )
{
	if ( !CanBecomeGhost( ignoreDeadTime ) )
	{
		if ( State_Get() != STATE_OBSERVER_MODE )
		{
			State_Transition( STATE_OBSERVER_MODE );
		}
		return;
	}

	// This will get changed to our real class in CTerrorPlayer::Spawn()
	SetPreSpawnClass( ZOMBIE_HUNTER );
	State_Transition( STATE_GHOST );

	if ( ignoreDeadTime && m_ghostSpawnClockMaxDelay <= 0 )
	{
		m_ghostSpawnClockMaxDelay = 1.0f;
		m_ghostSpawnClockCurrentDelay = m_ghostSpawnClockMaxDelay;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPZFinaleWaveStart( void )
{
	m_ghostOkForFinaleWave = true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanBecomeGhost( bool ignoreDeadTime )
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
	{
		m_ghostSpawnState = GHOST_SPAWN_VALID;
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( IsGhost() )
	{
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( IsAlive() )
	{
		m_ghostSpawnState = GHOST_SPAWN_VALID;
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( State_Get() == STATE_DEATH_ANIM || State_Get() == STATE_DEATH_WAIT_FOR_KEY )
	{
		m_ghostSpawnState = GHOST_SPAWN_VALID;
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( DirectorNoSpecials.GetBool() )
	{
		m_ghostSpawnState = GHOST_SPAWN_PAUSED_DEBUGGING;
		SetBecomeGhostAt( -1 );
		return false;
	}

	bool isFinaleOrBattlefieldPanicEvent = TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive();
	if ( !isFinaleOrBattlefieldPanicEvent )
	{
		//	Line of scrimmage means we can put ghosts into play during tank battles if the survivors run for the checkpoint
		if ( m_scrimmageType != SCRIMMAGE_TIMER && !ignoreDeadTime )
		{
			if ( !CTerrorGameRules::HasPlayerControlledZombies() )		
			{
				if ( !m_ghostSawSurvivorsOutsideFinaleArea && TheDirector->GetScriptedEventManager()->AreAllSurvivorsInBattlefield() )
				{
					m_ghostSpawnState = GHOST_SPAWN_PAUSED_IN_FINALE_AREA;
					SetBecomeGhostAt( -1 );
					return false;
				}
				else
				{
					m_ghostSawSurvivorsOutsideFinaleArea = true;
				}
			}
		}
	}
	else
	{
		if ( !TheDirector->AreGhostsAllowedInFinale() )
		{
			m_ghostSpawnState = GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES;
			SetBecomeGhostAt( -1 );
			return false;
		}
	}


	if ( TheDirector->IsFinaleWon() || TheDirector->IsFinaleEscapeInProgress() )
	{
		m_ghostSpawnState = GHOST_SPAWN_PAUSED_MISSION_OVER;
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( !TheDirector->HasAnySurvivorLeftSafeArea() && TheDirector->GetChallengeMode()->TankRun() )
	{
		m_ghostSpawnState = GHOST_SPAWN_PAUSED_IN_START_AREA;
		SetBecomeGhostAt( -1 );
		return false;
	}

	if ( !ignoreDeadTime && TheDirector->HasAnySurvivorLeftSafeArea() )	// If the round has not started yet, force instant respawn
	{
		float flMinTime = TheDirector->GetZombieGhostDelayMin();
		float flMaxTime = TheDirector->GetZombieGhostDelayMax();
		float flSpawnTime = flMaxTime;

		if ( CTerrorGameRules::IsSurvivalMode() )
		{
			// Survival mode runs it's own timers
			flSpawnTime = TheDirector->GetSpecialRespawnInterval();
		}
		else
		{
			float radius = GetScrimmageSphereRadius();
			Vector center = GetScrimmageSphereCenter();
			m_ghostSpawnState = GHOST_SPAWN_VALID;

			FarthestSurvivorScan farScan( center, NULL, true );
			ForEachSurvivor( farScan );

			CTerrorPlayer *farPlayer = farScan.GetPlayer();
			if ( farPlayer )
			{
				Extent e;
				if ( farPlayer->IsDucked() )
				{
					e.lo = farPlayer->GetAbsOrigin() + VEC_DUCK_HULL_MIN;
					e.hi = farPlayer->GetAbsOrigin() + VEC_DUCK_HULL_MAX;
				}
				else
				{
					e.lo = farPlayer->GetAbsOrigin() + VEC_HULL_MIN;
					e.hi = farPlayer->GetAbsOrigin() + VEC_HULL_MAX;
				}

				float playerRadius = e.lo.DistTo( e.hi ) * 0.5f;
				float playerDist = farPlayer->WorldSpaceCenter().DistTo( center ) + playerRadius;
				m_survivorsLineOfScrimmageDistance = radius - playerDist;

				// Reduce spawn time based on the survivor movement.
				// Closer the survivors are to the scrimmage radius, the faster PZ spawn.
				flSpawnTime = RemapValClamped( playerDist, 0, radius, flMaxTime, flMinTime );
			}
		}

		// Reduce spawn times if the Zombie team is shorthanded
		float flBotDelayTime = 0.f;
		int iPZs = TheDirector->GetPlayerCount( TEAM_ZOMBIE, CDirector::HUMAN_ONLY );
		int iMaxInfected = TheDirector->GetMaxPlayerZombies();
		if ( iPZs < iMaxInfected )
		{
			float flPreviousSpawnTime = flSpawnTime;
			flSpawnTime = MAX( flSpawnTime * ( iPZs / ((float)iMaxInfected) ), ZombieGhostMinSpawnTime.GetFloat() );

			// Player just got a spawn time reduction, so add that time back into one of the bots
			flBotDelayTime = MAX( flPreviousSpawnTime - flSpawnTime, 0.f );
		}

		// Reduce time if someone is in a breakaway
		if ( ZombieGhostRunnerSpawnMultiplier.GetFloat() != 0.f &&
			!( TheDirector->IsTankInPlay() || TheDirector->IsWitchInPlay() || TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() ) )
		{
			CTerrorPlayer *pHighestFlowSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
			if ( pHighestFlowSurvivor && !pHighestFlowSurvivor->IsIncapacitated() && !pHighestFlowSurvivor->IsDominatedBySpecialInfected() && !pHighestFlowSurvivor->IsHangingFromLedge() )
			{
				AmbulatorySurvivorCollector survivorsUp;
				ForEachSurvivor( survivorsUp );
				bool bHaveRunner = ( survivorsUp.m_survivor.Count() > 1 );
				bool bTeamIncapImminent = true;
				if ( bHaveRunner )
				{
					for ( int i = 0; i < survivorsUp.m_survivor.Count(); i++ )
					{
						CTerrorPlayer *pSurvivor = survivorsUp.m_survivor[i];
						if ( pSurvivor != pHighestFlowSurvivor )
						{
							if ( pSurvivor->GetHealth() + pSurvivor->GetHealthBuffer() > 5 )
							{
								bTeamIncapImminent = false;
							}
							if ( pHighestFlowSurvivor->GetFlowDistance() - pSurvivor->GetFlowDistance( ) < ZombieGhostRunnerSpawnMultiplierDist.GetFloat() )
							{
								bHaveRunner = false;
								break;
							}
							else
							{
								float distSq = pHighestFlowSurvivor->GetAbsOrigin().DistToSqr( pSurvivor->GetAbsOrigin() );

								if ( distSq < Sqr( 100.f * 12.f ) )
								{
									bHaveRunner = false;
									break;
								}
							}
						}
					}
				}
				// If out of range of all other survivors
				if ( bHaveRunner && !bTeamIncapImminent )
				{
					flSpawnTime = MAX( flSpawnTime * ZombieGhostRunnerSpawnMultiplier.GetFloat(), ZombieGhostMinSpawnTime.GetFloat() );
				}
			}
		}

		if ( TheDirector->GetChallengeMode()->TankRun() )
		{
			// Use a flat respawn time
			flSpawnTime = TheDirector->GetTankRunSpawnDelay();
		}

		if ( m_flBecomeGhostAt == -1 )
		{
			// Just started waiting to ghost.
			SetBecomeGhostAt( gpGlobals->curtime + flSpawnTime );
			TheDirector->DelayNextSpecialBotSpawn( flBotDelayTime );

			//flSpawnTime is how long of a wait we have until we spawn...Need to get this info to the client.
			IGameEvent *event = gameeventmanager->CreateEvent( "ghost_spawn_time" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				event->SetInt( "spawntime", flSpawnTime );
				gameeventmanager->FireEvent( event );
			}
			
			m_scrimmageType = SCRIMMAGE_TIMER;
			m_ghostSpawnState = GHOST_SPAWN_VALID;
		}
		else if ( !g_PreserveGhostTime && (m_flBecomeGhostAt - gpGlobals->curtime) - flSpawnTime > 3.0 )
		{
			// The survivors have moved far enough that we really want to spawn >3s faster
			// Adjust our spawn times appropriately.
			SetBecomeGhostAt( gpGlobals->curtime + flSpawnTime );
		}

		return ( m_flBecomeGhostAt < gpGlobals->curtime );
	}

	m_ghostSpawnState = GHOST_SPAWN_VALID;
	return true;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetTimeUntilGhostCanMaterialize( void ) const
{
	if ( !IsGhost() )
		return -1.0f;

	return m_ghostSpawnClockCurrentDelay;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AllowImmediateGhostSpawn( void )
{
	m_ghostCanSpawnBeforeSurvivorsLeaveSafety = true;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetBecomeGhostAt( float flBecomeGhostAt )
{
	m_flBecomeGhostAt = flBecomeGhostAt;

	CTerrorPlayerResource *pTerrorPR = dynamic_cast< CTerrorPlayerResource * >( g_pPlayerResource );
	if ( pTerrorPR )
	{
		pTerrorPR->SetBecomeGhostAt( entindex(), flBecomeGhostAt );
	}
}

//--------------------------------------------------------------------------------------------------------
Vector FindGhostSpawnPosition( CTerrorPlayer *leadSurvivor, CTerrorPlayer *pGhost, float targetFlow )
{
	if ( CTerrorGameRules::IsVersusMode() )
		return leadSurvivor->GetAbsOrigin();

	TerrorNavArea *startArea = leadSurvivor->GetLastKnownArea();
	if ( !startArea )
		return leadSurvivor->GetAbsOrigin();

	CNavArea::MakeNewMarker();
	TerrorNavArea *area = startArea;
	TerrorNavArea *prevArea = NULL;
	while ( area && area->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL ) < targetFlow && !area->IsMarked() )
	{
		area->Mark();
		prevArea = area;
		area = area->GetNextEscapeStep();
	}

	if ( area && prevArea != area )
	{
		Vector pos( area->GetCenter() );
		if ( TheZombieManager->CanZombieSpawnHere( pos, area, pGhost->GetClass(), false, pGhost ) )
		{
			return pos;
		}
	}

	return leadSurvivor->GetAbsOrigin();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::WarpGhostToInitialPosition( bool initial )
{
	if ( !IsGhost() )
		return;

	Vector pos( GetAbsOrigin() );

	bool foundPos = false;
	bool bOnElevator = false;
	CBasePlayer *preferedLookAt = NULL;

	bool bAutoSpawnGhostInFinale = TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsCustomPanicFinale() && ( ZombieFinaleGhostWarpToSurvivor.GetInt() == 0 || GetClass() == ZOMBIE_TANK );
	if ( bAutoSpawnGhostInFinale || TheDirector->GetChallengeMode()->AutoSpawnInfectedGhosts() )
	{
		// Start ghosts out in the world.
		const int maxTries = 10;
		if ( TheZombieManager->GetRandomPZSpawnPosition( GetClass(), maxTries, this, &pos ) )
		{
			SetAbsOrigin( pos );
			foundPos = true;
		}
	}

	// Brock H. - TRS - 11/03/2010
	// Allow players to cycle through different survivors by pressing E
	if ( !IsBot() && !foundPos )	
	{
		const int nLastTarget = m_nGhostWarpTarget;
		
		do 
		{
			// cycle through the survivors
			++m_nGhostWarpTarget;
			if ( m_nGhostWarpTarget < SURVIVOR1 || m_nGhostWarpTarget > SURVIVOR4 )
			{
				m_nGhostWarpTarget = SURVIVOR1;
			}

			// Get the player for this character type
			if (CTerrorPlayer *pTarget = GetPlayerByCharacter((SurvivorCharacterType)m_nGhostWarpTarget))
			{
				// Skip dead players, or players on elevators
				if ( pTarget->IsAlive() && !pTarget->IsOnElevator() )
				{
					// skip them if their noise level is low (they won't glow 'cause they're being sneaky)
					// to do this, we're checking time in seconds since the value from GetNoiseLevel is sort of misleading (see client v server notion of this)
					// note that all the time values below are in seconds
					const float timeSinceNoise = gpGlobals->curtime - pTarget->m_noiseLevelTime;	// how long its been since we generated noise
					const float noiseFadeTime = pTarget->m_noiseLevel / ZombieNoiseLevelFadeRate.GetFloat();	// # of seconds to fade to no sound, based on last noise we made
					const float noiseHoldTime = ZombieNoiseLevelHoldTime.GetFloat();	// amount of time where noise is held at full brightness
					const float thresholdTime = 0.25f;	// if there is less than this much time left, we can't jump to this player (might already be faded on client)
					const bool isGlowing = (noiseFadeTime + noiseHoldTime - timeSinceNoise) > thresholdTime;					

					if ( isGlowing )
					{
						// try to find a random spot nearby
						TerrorNavArea *startArea = pTarget->GetLastKnownArea();
						Vector testPos = startArea ? startArea->GetCenter() : pTarget->GetAbsOrigin();
						if ( FindNearbySpawnSpot( this, &testPos, TEAM_UNASSIGNED, true, 100.0f ) )	
						{
							foundPos = true;			// success!
							pos = testPos;				// save this position
							SetAbsOrigin( pos );		// jump to it					
							preferedLookAt = pTarget;	// try to face the current target							
							m_ghostSpawnClockCurrentDelay = MAX( 1, m_ghostSpawnClockCurrentDelay );	// add a delay so that we can't spawn on top of the survivors this frame. 
						}
					}
				}
			}

		} 
		while (!foundPos && m_nGhostWarpTarget != nLastTarget);	// stop if we've found somebody or cycled through all of them

	}

	if ( !foundPos )
	{
		CTerrorPlayer *pPlayer = NULL;

		if ( initial && CTerrorGameRules::IsScavengeMode() )
		{
			AmbulatorySurvivorCollector survivors;
			ForEachSurvivor( survivors );

			const int nCount = survivors.m_survivor.Count();
			if ( nCount > 0 )
			{
				int idx = RandomInt( 0, nCount - 1 );
				pPlayer = survivors.m_survivor[idx];
			}
		}

		if ( !pPlayer )
		{
			HighestFlowDistance highest( TEAM_SURVIVOR, (HighestFlowDistance::IgnoreType)0x01 );
			ForEachTerrorPlayer( highest );
			pPlayer = highest.m_player;
		}

		if ( pPlayer )
		{
			// Ideally, spawn near the lead survivor
			pos = pPlayer->GetAbsOrigin();
			
			CFuncElevator *pElevator = pPlayer->GetElevator();

			bool bFindSpawnSpot = !TheDirector->IsFinale() && m_scrimmageType != SCRIMMAGE_TIMER;
			
			if ( CTerrorGameRules::HasPlayerControlledZombies() )
			{
				bFindSpawnSpot = true;

				if ( pElevator )
				{
					bFindSpawnSpot = false;
				}
			
				if ( pPlayer->IsDucking() || ( pPlayer->GetFlags() & FL_DUCKING ) )
				{
					m_nButtons |= IN_DUCK;
					AddFlag( FL_DUCKING );
					m_Local.m_bDucked = true;
					m_Local.m_bDucking = true;
					m_Local.m_nDuckTimeMsecs = 0;
					SetViewOffset( VEC_DUCK_VIEW );
					SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
				}
			}

			if ( bFindSpawnSpot )
			{
				const float GhostSpawnDistance = ZombieGhostSpawnDistance.GetFloat();
				float targetFlow = m_lineOfScrimmageFlow + GhostSpawnDistance;
				pos = FindGhostSpawnPosition( pPlayer, this, targetFlow );
				SetAbsOrigin( pos );

				if( m_ghostSpawnClockCurrentDelay == 0 && !IsBot() )
				{
					m_ghostSpawnClockCurrentDelay = 1.0f;
				}

				foundPos = true;
			}

			if ( !foundPos )
			{
				// if lead player is on a moving elevator, try to spawn at his destination floor
				if ( pElevator )
				{
					const FloorInfo *pFloor = pElevator->GetFloor( pElevator->GetDestinationFloor() );
					if ( pFloor )
					{
						pos.z += ( pFloor->height - pElevator->GetCurrentHeight( "CTerrorPlayer::WarpGhostToInitialPosition" ) );
						bOnElevator = true;
					}
				}
			}
		}
		else
		{
			SurvivorCollector survivors;
			ForEachSurvivor( survivors );

			const int nCount = survivors.m_survivor.Count();
			if ( nCount > 0 )
			{
				// Fallback for nav errors - pick a random survivor to spawn by
				int idx = RandomInt( 0, nCount - 1 );
				pos = survivors.m_survivor[idx]->GetAbsOrigin();
			}
			else
			{
				// If there are no survivors, just spawn in a checkpoint/player start
				GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &pos );
			}
		}

		if ( foundPos )
		{
			// origin is set already
		}
		else if ( FindNearbySpawnSpot( this, &pos, TEAM_UNASSIGNED, true, 100.0f ) )
		{
			SetAbsOrigin( pos );
		}
		else
		{
			if ( FindNearbySpawnSpot( this, &pos, TEAM_UNASSIGNED, true, 1000.0f ) )
			{
				SetAbsOrigin( pos );
			}
			else
			{
				GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &pos );
				SetAbsOrigin( pos );
			}
		}
	}

	if ( !foundPos )
	{
		m_Local.m_bDucked = true;
		m_Local.m_bDucking = false;
		AddFlag( FL_DUCKING );
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}

	if ( !bOnElevator )
	{
		CBasePlayer *target = preferedLookAt;
		
		if ( NULL == target )
		{
			// PC zombies spawn facing the nearest visible survivor (or nearest survivor, if none are visible)
			ClosestSurvivorScan scan( GetAbsOrigin(), NULL, ClosestSurvivorScan::INCLUDE_INCAPACITATED );
			ForEachTerrorPlayer( scan );
			target = scan.GetPlayer();
		}

		if ( target )
		{
			QAngle angles;
			VectorAngles( target->GetAbsOrigin() - GetAbsOrigin(), angles );

			if ( target->GetAbsOrigin().DistTo( GetAbsOrigin() ) < 64.0f )
			{
				angles[PITCH] = 0.0f;
			}

			SnapEyeAngles( angles );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnEnterGhostState( void )
{
	return Named::CTerrorPlayer_OnEnterGhostState.Invoke( [&]() -> void
	{
	//UTIL_LogPrintf( "%s enters %s spawn mode\n", TheLog()->FormatPlayer( this ), ZombieClassName( GetClass() ) );


	GetMusic()->ClearDeathDSP();
	StopObserverMode();
	SetMoveType( MOVETYPE_WALK );
	RemoveSolidFlags( FSOLID_NOT_SOLID );
	m_Local.m_iHideHUD = 0;
	PhysObjectWake();

	m_isGhost = true;
	m_ghostCanSpawnBeforeSurvivorsLeaveSafety = false;
	m_ghostSawSurvivorsOutsideFinaleArea = true;	// this is used before ghost state now - need to rename if we stick with Line of Scrimmage

	g_ZombieClass = m_zombieClass;
	Spawn();
	m_nButtons = 0;
	SetNextThink( TICK_NEVER_THINK );

	m_Local.m_bDrawViewmodel = true;
	EnableControl( true );
	SetViewEntity( NULL );
	m_Local.m_iHideHUD &= ~HIDEHUD_ALL;

	WarpGhostToInitialPosition( true );

	SetModelFromClass();

	m_ghostStateThrottleTimer.Start( 0.0f );
	m_ghostSpawnState = GHOST_SPAWN_VALID;
	int maxDelay = TheDirector->GetTimeUntilNextGhostWave( GetDeadDuration() );
	if ( maxDelay > m_currentGhostMaterializationTime - gpGlobals->curtime )
	{
		maxDelay = m_currentGhostMaterializationTime - gpGlobals->curtime;
		maxDelay = MAX( 1, maxDelay );
	}
	if ( m_lineOfScrimmageFlow > 0 || m_rearLineOfScrimmageFlow > 0 )
	{
		maxDelay = 1.0f;
	}
	else
	{
		maxDelay = ZombieGhostDuration.GetFloat();
	}
	m_ghostSpawnClockMaxDelay = maxDelay;
	m_ghostSpawnClockCurrentDelay = m_ghostSpawnClockMaxDelay;
	m_ghostAISpawnDelayTimer.Start( RandomFloat( 0.0f, 15.0f ) );

	if ( gpGlobals->eLoadType != MapLoad_Background && (GetViewEntity() == this || GetViewEntity() == NULL) )
	{
		KeyValues *data = new KeyValues("data");
		data->SetInt( "zombieClass", GetClass() );
		ShowViewPortPanel( PANEL_SPAWNMODE_BAR, true, data );
		data->deleteThis();
	}

/*	// Disabled auto-spawning in finales
	if ( CTerrorGameRules::IsVersusMode() && TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsGauntletFinale() && !TheDirector->GetScriptedEventManager()->IsCustomPanicFinale() )
	{
		if ( !IsBot() )
		{
			MaterializeFromGhost();
		}
	}
*/

	if ( TheDirector->GetChallengeMode()->TankRun() && !IsBot() )
	{
		MaterializeFromGhost();
	}

	// Taken from Music.cpp
	
/*	if (IsNetClient() )
	{
		// Ghost effect
		CSingleUserRecipientFilter user( this );
		const char *volume = engine->GetClientConVarValue( entindex(), "snd_musicvolume" );
		if ( volume && atof( volume ) > 0.0f )
		{
			enginesound->SetPlayerDSP( user, 142, false );
		}
	}*/
	}, this );
}



//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we are farther along the escape route than the given player
 */
bool CTerrorPlayer::IsAheadOf( CTerrorPlayer *player ) const
{
	if ( player == NULL || player->GetLastKnownArea() == NULL )
	{
		return false;
	}

	TerrorNavArea *playerArea = player->GetLastKnownArea();

	// Walk escape route and determine which area I'm closest to.  
	// If it's lower flow than the player's current area, I must be behind him.
	TerrorNavArea *area = TheTerrorNavMesh()->GetZeroFlowArea();

	CNavArea::MakeNewMarker();

	TerrorNavArea *closeArea = NULL;
	float closeRangeSq = 99999999.9f;

	while( area && !area->IsMarked() )
	{
		area->Mark();

		float rangeSq = area->GetDistanceSquaredToPoint( GetAbsOrigin() );

		if ( rangeSq < closeRangeSq )
		{
			closeArea = area;
			closeRangeSq = rangeSq;
		}

		if ( ZombieDebugSpawnAhead.GetBool() )
		{
			area->DrawFilled( 0, 255, 0, 100, 1.1f );
		}

		area = area->GetNextEscapeStep();
	}	

	if ( closeArea && ZombieDebugSpawnAhead.GetBool() )
	{
		closeArea->DrawFilled( 255, 0, 0, 255, 1.1f );
	}

	return ( closeArea && playerArea->GetFlowDistance() < closeArea->GetFlowDistance() );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPreThinkGhostState( void )
{
	if ( TheDirector->IsInTransition() )
	{
		// don't process Ghosts during a transition, as the nav mesh may be invalid, etc.
		return;
	}

	if ( m_ghostStateThrottleTimer.IsElapsed() )
	{
		//int line = 10;

		m_ghostStateThrottleTimer.Start( 0.25f );

		m_ghostSpawnState = GHOST_SPAWN_VALID;

		if ( DirectorNoSpecials.GetBool() )
		{
			m_ghostSpawnState |= GHOST_SPAWN_PAUSED_DEBUGGING;
		}

		if ( TheDirector->IsTempoRelaxing() && ZombieGhostCooldown.GetBool() )
		{
			m_ghostSpawnState |= GHOST_SPAWN_PAUSED_COOLDOWN;
		}


		if ( !TheDirector->HasAnySurvivorLeftSafeArea() && !ZombieGhostsSpawnInStart.GetBool() && !m_ghostCanSpawnBeforeSurvivorsLeaveSafety)
		{
			m_ghostSpawnState |= GHOST_SPAWN_PAUSED_IN_START_AREA;
		}

		if ( CTerrorGameRules::IsSurvivalMode() && !TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
		{
			m_ghostSpawnState |= GHOST_SPAWN_PAUSED_IN_FINALE_AREA;
		}

		if ( !CTerrorGameRules::IsScavengeMode() && !CTerrorGameRules::IsSurvivalMode() && !TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() )
		{
			SurvivorsInBattlefieldScan inFinaleOrBattlefieldArea;
			if ( ForEachTerrorPlayer( inFinaleOrBattlefieldArea ) && !inFinaleOrBattlefieldArea.m_isTeamEmpty )
			{
				// Survivors are in the finale area.  If we were ghosting before they entered, allow us to spawn still, so we don't break the contract.
				if ( !m_ghostSawSurvivorsOutsideFinaleArea )
				{
					m_ghostSpawnState |= GHOST_SPAWN_PAUSED_IN_FINALE_AREA;
				}
			}
			else
			{
				m_ghostSawSurvivorsOutsideFinaleArea = true;
			}
		}

		if ( TheDirector->IsFinaleWon() )
		{
			m_ghostSpawnState |= GHOST_SPAWN_PAUSED_MISSION_OVER;
		}
		else if ( TheDirector->IsFinale() )
		{
			if ( !TheDirector->AreGhostsAllowedInFinale() )
			{
				m_ghostSpawnState |= GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES;
			}
		}

		// Update spawning clocks
		if ( m_ghostSpawnClockMaxDelay <= 0 )
		{
			m_ghostSpawnClockMaxDelay = TheDirector->GetTimeUntilNextGhostWave();
			m_ghostSpawnClockCurrentDelay = m_ghostSpawnClockMaxDelay;
		}
		else
		{
			if ( m_ghostSpawnClockCurrentDelay > 0 && (GetGhostPausedSpawnState() & GHOST_SPAWN_PAUSED_IN_START_AREA) == 0 )
			{
				m_ghostSpawnClockCurrentDelay = m_ghostSpawnClockCurrentDelay - 1;
			}
		}

		// Give the bot a chance to choose a nav area in which to spawn
		bool canBotSpawn = GetGhostPausedSpawnState() == GHOST_SPAWN_VALID && m_ghostSpawnClockMaxDelay > 0 && m_ghostSpawnClockCurrentDelay == 0;
		if ( IsBot() && canBotSpawn )
		{
			// Bot ghosts don't know how to find a good area.  Warp them around.
			const int maxTries = 10;

			Vector spawnPos;
			if ( TheZombieManager->GetRandomPZSpawnPosition( GetClass(), maxTries, this, &spawnPos ) )
			{
				SetAbsOrigin( spawnPos );
			}
		}

		// Make sure this nav area doesn't have any restrictions
		TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
		if ( area && !area->IsOverlapping( GetAbsOrigin(), 100.0f ) )
		{
			area = NULL; // off the mesh
		}

		if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR, VMT_DISREGARD_FOV, 0.0f, area ) )
		{
			m_ghostSpawnState |= GHOST_SPAWN_IN_SIGHT;
		}

		GhostProximityScan scan( this );
		ForEachSurvivor( scan );
		if ( scan.TooClose() )
		{
			m_ghostSpawnState |= GHOST_SPAWN_TOO_CLOSE;
		}

		if ( area )
		{
			// Can't spawn in a checkpoint, rescue vehicle, or rescue closet
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !CTerrorGameRules::IsScavengeMode() )
			{
				const Checkpoint *lastCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
				// Don't let them spawn in the end checkpoint ever and don't let them spawn in first checkpoint until all the survivors leave
				if ( ( lastCheckpoint && lastCheckpoint->ContainsArea( area ) ) || !TheDirector->HaveAllSurvivorsLeftSafeArea() )
				{
					m_ghostSpawnState |= GHOST_SPAWN_RESTRICTED_AREA;
				}
			}
			else if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
			{
				m_ghostSpawnState |= GHOST_SPAWN_RESTRICTED_AREA;
			}
		}

		// Check if we're going through a door or other solid object right now
		Ray_t ray;
		trace_t trace;
		ray.Init( GetAbsOrigin(), GetAbsOrigin(), GetPlayerMins(), GetPlayerMaxs() );
		UTIL_TraceRay( ray, PlayerSolidMask(), this, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );
		if ( (trace.contents & PlayerSolidMask()) != 0 && trace.m_pEnt != NULL )
		{
			m_ghostSpawnState |= GHOST_SPAWN_INSIDE_ENTITY;
		}
	}

	bool canSpawn = m_ghostSpawnState == GHOST_SPAWN_VALID && m_ghostSpawnClockMaxDelay > 0 && m_ghostSpawnClockCurrentDelay == 0;;
	if ( canSpawn )
	{
		bool wantsToSpawn = ( ( m_afButtonReleased & IN_ATTACK ) != 0 ) || ( IsBot() && m_ghostAISpawnDelayTimer.IsElapsed() );
		if ( wantsToSpawn )
		{
			MaterializeFromGhost();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeaveGhostState( void )
{
	ShowViewPortPanel( PANEL_SPAWNMODE_BAR, false );
	m_isGhost = false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::MaterializeFromGhost( void )
{
	return Named::CTerrorPlayer_MaterializeFromGhost.Invoke( [&]() -> void
	{
	UTIL_LogPrintf( "%s materialized from spawn mode as a %s\n", GetPlayerName(), ZombieClassName( GetClass() ) );

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS+1; ++i )
	{
		memset( &m_currentStats[i], 0, sizeof( PZStatsType ) );
	}

	EmitPrivateSound( "PlayerZombie.BecomeReal" );

	// Materialize!
	State_Transition( STATE_ACTIVE );
	PZSpawnMusic pzMusic(ZOMBIE_BOOMER);
	switch ( GetClass() )
	{
	case ZOMBIE_BOOMER:
		// start boomer gurgling
		EmitTrackedSound( "BoomerZombie.Gurgle" );
		//ForEachTerrorPlayer(pzMusic);
		GetMusic()->OnBoomerSpawn();
		// Register this boomer with the visibility monitor.
		VisibilityMonitor_AddEntity( this, BoomerNearDist.GetFloat(), &CTerrorPlayer::BoomerVisibilityMonitorCallback, NULL );
		break;
	case ZOMBIE_SMOKER:
		//pzMusic.m_type = ZOMBIE_SMOKER;
		//ForEachTerrorPlayer(pzMusic);
		GetMusic()->OnSmokerSpawn();
		break;
	case ZOMBIE_HUNTER:
		//pzMusic.m_type = ZOMBIE_HUNTER;
		//ForEachTerrorPlayer(pzMusic);
		GetMusic()->OnHunterSpawn();
		break;
	case ZOMBIE_JOCKEY:
		//pzMusic.m_type = ZOMBIE_JOCKEY;
		//ForEachTerrorPlayer(pzMusic);
		GetMusic()->OnJockeySpawn();
		break;
	case ZOMBIE_SPITTER:
		GetMusic()->OnSpitterSpawn();
		break;
	case ZOMBIE_CHARGER:
		//pzMusic.m_type = ZOMBIE_CHARGER;
		//ForEachTerrorPlayer(pzMusic);
		GetMusic()->OnChargerSpawn();
		break;
//	default:
//		break;
	}

	PhysicsRemoveTouchedList( this );

	IGameEvent *event = gameeventmanager->CreateEvent( "player_spawn" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	CBaseAbility *ability = GetCustomAbility();
	if ( ability )
	{
		const float DebounceDelay = 1.0f;
		ability->SetSupressionTimer( DebounceDelay );
	}

	// Turn off ghost sound effects
	/*if (IsNetClient() )
	{
		// Ghost effect
		CSingleUserRecipientFilter user( this );
		const char *volume = engine->GetClientConVarValue( entindex(), "snd_musicvolume" );
		if ( volume && atof( volume ) > 0.0f )
		{
			enginesound->SetPlayerDSP( user, 0, false );
		}
	}*/
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnEnterIntroCameraState( void )
{
	ShowViewPortPanel( PANEL_SPECGUI, false );
	ShowViewPortPanel( PANEL_ZOMBIE_INTRO, true );

	StartObserverMode( OBS_MODE_FIXED );

	// Important to set MOVETYPE_NONE or our physics object will fall while we're sitting at one of the intro cameras.
	SetMoveType( MOVETYPE_NONE );
	AddSolidFlags( FSOLID_NOT_SOLID );

	PhysObjectSleep();

	m_Local.m_iHideHUD |= HIDEHUD_CROSSHAIR;

	MoveToNextIntroCamera();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPreThinkIntroCameraState( void )
{
	// Verify some state.
	Assert( IsSolidFlagSet( FSOLID_NOT_SOLID ) );
	Assert( GetAbsVelocity().Length() == 0 );

	// Update whatever intro camera it's at.
	if( m_pIntroCamera && (gpGlobals->curtime >= m_fIntroCamTime) )
	{
		ShowViewPortPanel( PANEL_SPECGUI, false );
		MoveToNextIntroCamera();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeaveIntroCameraState( void )
{
	m_Local.m_iHideHUD &= ~HIDEHUD_CROSSHAIR;

	ShowViewPortPanel( PANEL_ZOMBIE_INTRO, false );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeaveDeathAnimState( void )
{
	CBaseEntity *viewEntity = GetViewEntity();
	if ( viewEntity != this && viewEntity != NULL && viewEntity->ClassMatches( "point_deathfall_camera" ) )
	{
		if ( TheDirector->IsMissionOver() )
		{
			Teleport( &viewEntity->GetAbsOrigin(), &viewEntity->GetAbsAngles(), NULL );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeaveDeathWaitForKeyState( void )
{
	CBaseEntity *viewEntity = GetViewEntity();
	if ( viewEntity != this && viewEntity != NULL && viewEntity->ClassMatches( "point_deathfall_camera" ) )
	{
		ClearZoomOwner();
		SetFOV( this, 0 );
		SetViewEntity( NULL );

		if ( TheDirector->IsMissionOver() )
		{
			Teleport( &viewEntity->GetAbsOrigin(), &viewEntity->GetAbsAngles(), NULL );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ShowBlurFade( void )
{
	if ( IsBot() )
		return;

	CSingleUserRecipientFilter filter( this );
	filter.MakeReliable();

	UserMessageBegin( filter, "BlurFade" );
	MessageEnd();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ShowTransitionStats( void )
{
	if ( IsBot() )
		return;

	if ( CommandLine()->FindParm("-makedevshots") )
		return;

	CSingleUserRecipientFilter filter( this );
	filter.MakeReliable();

	UserMessageBegin( filter, "ShowStats" );
	MessageEnd();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnIncapacitatedSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].incaps;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].incaps;

	IncrementPZIncaps();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnKilledSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].kills;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].kills;

	IncrementPZKills();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPouncedSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].pounces;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].pounces;

	IncrementPZPounces();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLungedSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].lunges;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].lunges;

	IncrementPZPushes();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPulledSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	CTerrorPlayer *victim = m_tongueVictim->Get();
	if ( victim )
		++victim->m_currentStats[survivor].pulls;

	++m_currentStats[survivor].pulls;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].pulls;

	IncrementPZPulled();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnChokedSurvivor( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	CTerrorPlayer *victim = m_tongueVictim->Get();
	if ( victim )
		++victim->m_currentStats[survivor].chokes;

	++m_currentStats[survivor].chokes;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].chokes;

	IncrementPZHung();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHitSurvivorWithVomit( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].vomits;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].vomits;

	IncrementPZVomited();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHitSurvivorWithBoomerBomb( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].splats;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].splats;

	IncrementPZBombed();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHitSurvivorWithClaw( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].claws;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].claws;

	CTerrorPlayer *pPlayerHit = GetPlayerByCharacter( survivor );

	if ( IsA( ZOMBIE_TANK ) )
	{
		IncrementPZTankPunches();

		if ( pPlayerHit->IsJockeyVictim() )
		{
			pPlayerHit->GetJockeyAttacker()->OnRideEnded();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHitSurvivorWithTankRock( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].throws;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].throws;

	IncrementPZTankThrows();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnHitSurvivorWithTankPhysics( SurvivorCharacterType survivor )
{
	if ( survivor < 0 || survivor >= NUM_SURVIVOR_CHARACTERS )
	{
		return;
	}

	++m_currentStats[survivor].physicsHits;
	++m_currentStats[NUM_SURVIVOR_CHARACTERS].physicsHits;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::FlashlightTurnOn( bool playSound )
{
	if ( BaseClass::FlashlightTurnOn( playSound ) )
	{
		if ( !m_hasUsedFlashlight )
		{
			TerrorNavArea *lastArea = dynamic_cast< TerrorNavArea * >(GetLastKnownArea());
			if ( lastArea && !lastArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
			{
				AWARD_LOG(2, UTIL_VarArgs("%s(%d) -DarkMission- Turned on flashlight.\n", GetPlayerName(), GetUserID()) );
				m_hasUsedFlashlight = true;
			}
		}

		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::FlashlightTurnOff( bool playSound )
{
	if ( GetTeamNumber() == TEAM_ZOMBIE && IsAlive() && ZombieInfectedFlashlight.GetBool() )
		return;

	BaseClass::FlashlightTurnOff( playSound );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnEditDestroyNotify( CNavArea *deadArea )
{
	m_activeSet.FindAndRemove( (TerrorNavArea *)deadArea );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we can use two weapons currently
 */
bool CTerrorPlayer::CanDualWield( void ) const
{
	if ( m_dragTarget.Get() )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we are currently wielding the given weapon id
 */
bool CTerrorPlayer::IsWielding( CSWeaponID weaponID ) const
{
	CWeaponCSBase *weapon = GetActiveCSWeapon();

	return ( weapon && weapon->GetWeaponID() == weaponID );
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if we are currently wielding the given weapon type
*/
bool CTerrorPlayer::IsWieldingWeaponOfType( CSWeaponType weaponType ) const
{
	CWeaponCSBase *pWeapon = GetActiveCSWeapon();

	if ( pWeapon )
	{
		if ( pWeapon->GetCSWpnData().GetWeaponType() == weaponType )
			return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::OwnsWeaponOfType( CSWeaponType weaponType ) const
{
	for (int i=0;i<MAX_WEAPONS;i++) 
	{
		if ( m_hMyWeapons[i].Get() )
		{
			CWeaponCSBase *pWeapon = dynamic_cast< CWeaponCSBase * >( m_hMyWeapons[i].Get() );
			if ( pWeapon && weaponType == pWeapon->GetCSWpnData().GetWeaponType() )
				return true;
		}
	}
	
	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::TrackedSoundType::operator ==( const CTerrorPlayer::TrackedSoundType &other ) const
{
	return soundName == other.soundName;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Emits the sound, and tracks it for later StopSound
 */
void CTerrorPlayer::EmitTrackedSound( const char *sound, float duration )
{
	TrackedSoundType soundToTrack = { MAKE_STRING( sound ), (duration) ? gpGlobals->curtime + duration : 0 };

	int index = m_trackedSounds.Find( soundToTrack );
	if ( index != m_trackedSounds.InvalidIndex() )
	{
		TrackedSoundType &existingTrackedSound = m_trackedSounds[index];

		if ( duration == 0.0f || existingTrackedSound.endTime == 0.0f )
			return;

		float endTime = gpGlobals->curtime + duration;
		existingTrackedSound.endTime = MAX( existingTrackedSound.endTime, endTime );
		return;
	}

	EmitSound( sound );
	m_trackedSounds.AddToTail( soundToTrack );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Tracks the fact that we've emitted this sound so we can selectively StopSound later
 */
void CTerrorPlayer::TrackSound( const char *sound )
{
	TrackedSoundType soundToTrack = { MAKE_STRING( sound ), 0 };
	if ( m_trackedSounds.HasElement( soundToTrack ) )
	{
		return;
	}

	m_trackedSounds.AddToTail( soundToTrack );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Calls StopSound on a sound only if the sound has been started, to reduce bandwidth
 */
void CTerrorPlayer::StopTrackedSound( const char *sound )
{
	TrackedSoundType soundToStop = { MAKE_STRING( sound ), 0 };
	int index = m_trackedSounds.Find( soundToStop );
	if ( index == m_trackedSounds.InvalidIndex() )
	{
		return;
	}

	TrackedSoundType &existingTrackedSound = m_trackedSounds[index];
	if ( existingTrackedSound.endTime == 0.0f || existingTrackedSound.endTime >= gpGlobals->curtime )
	{
		StopSound( sound );
	}

	m_trackedSounds.FastRemove( index );
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::CanChangeName( void ) const
{
	if ( IsBot() )
		return true;

	if ( !m_nameChangeTimer.HasStarted() )
		return true;

	if ( m_nameChangeTimer.IsElapsed() )
		return true;

	return true;	// Steam should handle rate-limiting for us.
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::ChangeName( const char *pszNewName )
{
	const char *pszOldName = GetPlayerName();

#ifdef TERROR
	// don't bother for bots
	if ( !IsBot() )
#endif
	{
		// send colored message to everyone
		CReliableBroadcastRecipientFilter filter;
		UTIL_SayText2Filter( filter, this, false, "#Cstrike_Name_Change", pszOldName, pszNewName );

		// broadcast event
		IGameEvent * event = gameeventmanager->CreateEvent( "player_changename" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "oldname", pszOldName );
			event->SetString( "newname", pszNewName );
			gameeventmanager->FireEvent( event );
		}
	}

	SetPlayerName( pszNewName );

	const float NameChangeInterval = 10.0f;
	m_nameChangeTimer.Start( NameChangeInterval );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnUseEntityChanged( void )
{
	m_useEntityTimer.Start();
	CPropMountedGun *pMountedGun = dynamic_cast< CPropMountedGun * >( GetUseEntity() );
	m_usingMountedGun = pMountedGun != NULL;
	m_usingMountedWeapon = NULL != dynamic_cast< CBaseMountedWeapon * >( GetUseEntity() );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if this Survivor is actively fighting something
 */
bool CTerrorPlayer::IsInCombat( bool bIsInHurry ) const
{
	const float epsilon = 3.0f;
	const float twiceEpsilon = 6.0f;

	const float flHurryEpsilon = 1.5f;
	const float flHurryTwiceEpsilon = 3.0f;

	// Special-case jockey victimhood because you may have gotten jockeyed but not taken any damage yet
	if ( IsJockeyVictim() )  
	{
		return true;
	}

	if( !bIsInHurry )
	{
		// have I both seen and shot at an enemy since the epsilon?
		// NOTE: Even though GetTimeSinceThreatInLOS() will be true for wandering zombies up to 2000 units away,
		// the player must *also* have fired their weapon, presumably at those targets
		if ( GetTimeSinceLastFiredWeapon() < epsilon  && 
			GetTimeSinceThreatInLOS() < twiceEpsilon )
		{
			return true;
		}

		if ( GetTimeSinceAttackedByEnemy() < epsilon )
		{
			return true;
		}
	}
	else
	{
		if ( GetTimeSinceLastFiredWeapon() < flHurryEpsilon  && 
			GetTimeSinceThreatInLOS() < flHurryTwiceEpsilon )
		{
			return true;
		}

		if ( GetTimeSinceAttackedByEnemy() < flHurryEpsilon )
		{
			return true;
		}
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Return time since this Survivor was last in battle 
 */
float CTerrorPlayer::GetTimeSinceLastCombat( void ) const
{
	// max() is used here as a logical AND, since only if we fire and 
	// simultaneously see a threat did we "shoot at an enemy"
	float timeSinceShotAtAnEnemy = MAX( GetTimeSinceLastFiredWeapon(), GetTimeSinceThreatInLOS() );
	return MIN( timeSinceShotAtAnEnemy, GetTimeSinceAttackedByEnemy() );
}

extern ConVar ent_steadystate_cooldown;

//--------------------------------------------------------------------------------------------------------
int CTerrorPlayer::GetAvailableSteadyStateSlots( void )
{
	int slotsAvailable = BaseClass::GetAvailableSteadyStateSlots();
	if ( !slotsAvailable )
		return 0;

	// let him get in and get settled
	bool bSettled = ( (State_Get() == STATE_ACTIVE || State_Get() == STATE_GHOST) && 
		State_ElapsedTime() > ent_steadystate_cooldown.GetFloat() );
	if ( !bSettled )
	{
		return 0;
	}

	return slotsAvailable;
}


//--------------------------------------------------------------------------------------------------------
unsigned int CTerrorPlayer::GetPlayerReportID( void )
{
	if ( m_iPlayerReportID == 0 )
	{
		SetPlayerReportID( ++m_sCurrentPlayerReportID );
	}

	return m_iPlayerReportID;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetPlayerReportID( unsigned int id )
{
	m_iPlayerReportID = id;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::SetObserverMode( int mode )
{
	if ( GetObserverMode() == OBS_MODE_FIXED )
	{
		CSurvivorRescue *rescue = NULL;
		while ( (rescue = dynamic_cast< CSurvivorRescue * >(gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr )) ) != NULL )
		{
			if ( rescue->GetSurvivor() == this )
			{
				return false;
			}
		}
	}

	return BaseClass::SetObserverMode( mode );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnEnterRescueState( void )
{
	CSurvivorRescue *rescue = NULL;
	while ( (rescue = dynamic_cast< CSurvivorRescue * >(gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr )) ) != NULL )
	{
		if ( rescue->GetSurvivor() == this )
		{
			break;
		}
	}

	if ( rescue )
	{
		SetAbsOrigin( rescue->EyePosition() );
		StartObserverMode( OBS_MODE_FIXED );
	}
	else
	{
		Assert( false );
		StartObserverMode( OBS_MODE_ROAMING );
	}

	RemoveAllItems( true );

	// Set the player's speed
	ResetMaxSpeed();
	PhysObjectSleep();

	OnLeaveActiveState();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnPreThinkRescueState( void )
{
	CSurvivorRescue *rescue = NULL;
	while ( (rescue = assert_cast< CSurvivorRescue * >(gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr )) ) != NULL )
	{
		if ( rescue->GetSurvivor() == this )
		{
			SetAbsOrigin( rescue->EyePosition() );
			return;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnLeaveRescueState( void )
{
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::ShouldAttractAutoAim( CBaseEntity *pAimingEnt ) 
{ 
	if ( IsX360() || engine->IsDedicatedServerForXbox() )
	{
		if ( IsJockeyVictim() )
		{
			return true;
		}

		if ( IsGhost() || IsOnASurvivorTeam() )
		{
			// ignore ghosts or other survivors
			return false;
		}

		if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			if ( m_zombieClass == ZOMBIE_BOOMER )
			{
				// too dangerous for auto aim 
				return false;
			}

			return true;
		}
	}

	return BaseClass::ShouldAttractAutoAim( pAimingEnt ); 
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnOfferVocalized( CTerrorWeapon *weapon, CTerrorPlayer *intendedRecipient, bool ammoOnly )
{
	if ( !SpeakIfAllowed( "OfferItem", SPEECH_PRIORITY_NORMAL ) )
	{
		// If the OfferItem concept doesn't exist, try a generic "Weapon here!" kind of notification
		SpeakIfAllowed( "PlayerAlertGiveItem", SPEECH_PRIORITY_NORMAL );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsValidObserverTarget( CBaseEntity * target )
{
	if ( target == NULL )
		return false;

	if ( !target->IsPlayer() )
	{
		if ( dynamic_cast< CTransitioningPlayer * >(target) != NULL )
		{
			return true;  // can spec loading players
		}

		return false;
	}

	CTerrorPlayer *player = ToTerrorPlayer( target );

	if( player == this )
		return false; // We can't observe ourselves.

	if ( player->IsEffectActive( EF_NODRAW ) ) // don't watch invisible players
		return false;

	if ( player->m_lifeState == LIFE_RESPAWNABLE ) // target is dead, waiting for respawn
		return false;

	if ( player->m_lifeState == LIFE_DEAD || player->m_lifeState == LIFE_DYING )
	{
		if ( player->State_Get() != STATE_DEATH_ANIM )
		{
			return false;	// allow watching until 3 seconds after death to see death animation
		}
	}

	// check forcecamera settings for active players
	if ( GetTeamNumber() != TEAM_SPECTATOR )
	{
		switch ( mp_forcecamera.GetInt() )	
		{
		case OBS_ALLOW_ALL	:	break;
		case OBS_ALLOW_TEAM :	if ( GetTeamNumber() != target->GetTeamNumber() )
									return false;
			break;
		case OBS_ALLOW_NONE :	return false;
		}
	}

	// no-one spectates l4d1 survivors
	if ( target->GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return false;

	// Survivors NEVER spectate PZs
	if ( GetTeamNumber() == TEAM_SURVIVOR && target->GetTeamNumber() == TEAM_ZOMBIE && !DirectorSpectateSpecials.GetBool() )
		return false;

	// Don't spectate PZs if they are not playable
	if ( !CTerrorGameRules::HasPlayerControlledZombies() && !DirectorSpectateSpecials.GetBool() && target->GetTeamNumber() == TEAM_ZOMBIE )
		return false;

	if ( !PassesObserverFilter( player ) )
	{
		return false;
	}

	if ( GetTeamNumber() == TEAM_SPECTATOR )
	{
		FindBotSpectator findBot( this );	// can only spectate the bot we're going to take over
		ForEachTerrorPlayer( findBot );
		if ( findBot.m_survivorBot )
		{
			return player == findBot.m_survivorBot;
		}
		if ( findBot.m_zombieBot )
		{
			return player == findBot.m_zombieBot;
		}
	}

	return true;	// passed all test
}


//--------------------------------------------------------------------------------------------------------
CBaseEntity	*CTerrorPlayer::FindNextObserverTarget( bool bReverse )
{
	CUtlVector< CBaseEntity * > targets;
	CollectValidObserverTargets( &targets );
	if ( !targets.Count() )
		return NULL;

	CBaseEntity *oldTarget = m_hObserverTarget.Get();
	if ( !oldTarget )
	{
		return targets[0];
	}

	int index = targets.Find( oldTarget );
	if ( index == targets.InvalidIndex() )
	{
		return targets[0];
	}

	if ( bReverse )
	{
		--index;
		if ( index < 0 )
		{
			index = targets.Count() - 1;
		}
	}
	else
	{
		++index;
		if ( index >= targets.Count() )
		{
			index = 0;
		}
	}

	CBaseEntity *target = targets[index];

	return target;
}


//--------------------------------------------------------------------------------------------------------
class ObserverTargetCollector
{
	CTerrorPlayer *m_spectator;
	CUtlVector< CBaseEntity * > *m_targets;
public:
	ObserverTargetCollector( CTerrorPlayer *spectator, CUtlVector< CBaseEntity * > *targets ) : m_spectator( spectator ), m_targets( targets )
	{
	}

	bool operator() ( CBaseCombatCharacter *character )
	{
		if ( m_spectator->IsValidObserverTarget( character ) )
		{
			m_targets->AddToTail( character );
		}
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::CollectValidObserverTargets( CUtlVector< CBaseEntity * > *targets )
{
	if ( !targets )
		return;

	targets->RemoveAll();

	ObserverTargetCollector collector( this, targets );
	ForEachActor( collector );

	for ( int i=0; i<g_TransitioningPlayers.Count(); ++i )
	{
		if ( IsValidObserverTarget( g_TransitioningPlayers[i] ) )
		{
			targets->AddToTail( g_TransitioningPlayers[i] );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
Vector CTerrorPlayer::TryGetPathableLocationWithin( float flDist )
{
	if( flDist < 0 || !TheNavMesh->IsLoaded() )
	{
		return vec3_origin;
	}

	TerrorNavArea *pMyArea = (TerrorNavArea *)GetLastKnownArea();

	ShortestPathCost cost;
	CNavArea *closestArea = NULL;

	const NavAreaVector &activeAreaSet = GetActiveAreaSet();

	if( activeAreaSet.Count() == 0 )
		return vec3_origin;

	Vector vecBestPosition = vec3_origin;
	float flBestDist = 0.0f;

	for( int i = 0; i < 5; i++ )
	{
		int idx = RandomInt(0, activeAreaSet.Count() - 1 );
		TerrorNavArea *area = (TerrorNavArea *)activeAreaSet[ idx ];

		Vector spot = vec3_origin;

		if( !NavAreaBuildPath( pMyArea, area, NULL, NULL, cost, &closestArea, flDist, TEAM_SURVIVOR ) )
		{
			spot = closestArea->GetCenter();
		}
		else
		{
			spot = area->GetCenter();
		}

		if ( ( spot - GetAbsOrigin() ).Length2DSqr() > flBestDist )
		{
			flBestDist = ( spot - GetAbsOrigin() ).Length2DSqr();
			vecBestPosition = spot;
		}
	}

	return vecBestPosition;
}

//--------------------------------------------------------------------------------------------------------
// Throws the weapon forward from the given bone
bool CTerrorPlayer::ThrowWeapon( CTerrorWeapon *weapon, CTerrorPlayer *recipient, float forwardScale, const char *playerBoneName, const char *weaponBoneName )
{
	if ( !weapon )
		return false;

	if ( !weapon->CanBeDropped() )
		return false;	// don't ever drop this weapon

	Vector vForward;
	AngleVectors( EyeAngles(), &vForward, NULL, NULL );

	Vector weaponOrigin = GetAbsOrigin();
	weaponOrigin.z += GetViewOffset().z - 12.0f;

	Vector target( weaponOrigin + vForward * forwardScale );

	Weapon_Drop( weapon, &target, NULL );

	weapon->SetSolidFlags( FSOLID_NOT_STANDABLE | FSOLID_TRIGGER | FSOLID_USE_TRIGGER_BOUNDS );
	weapon->SetMoveCollide( MOVECOLLIDE_FLY_BOUNCE );

	weapon->SetWeaponModelIndex( weapon->GetCSWpnData().szWorldModel );

	//Find out the index of the ammo type
	int iAmmoIndex = weapon->GetPrimaryAmmoType();

	//If it has an ammo type, find out how much the player has
	if( iAmmoIndex != -1 )
	{
		// Check to make sure we don't have other weapons using this ammo type
		bool bAmmoTypeInUse = false;
		if ( IsAlive() && GetHealth() > 0 )
		{
			for ( int i=0; i<MAX_WEAPONS; ++i )
			{
				CBaseCombatWeapon *pOtherWeapon = GetWeapon(i);
				if ( pOtherWeapon && pOtherWeapon != weapon && pOtherWeapon->GetPrimaryAmmoType() == iAmmoIndex )
				{
					bAmmoTypeInUse = true;
					break;
				}
			}
		}

		if ( !bAmmoTypeInUse )
		{
			int iAmmoToDrop = GetAmmoCount( iAmmoIndex );

			//Add this much to the dropped weapon
			weapon->SetExtraAmmoCount( iAmmoToDrop );

			//Remove all ammo of this type from the player
			SetAmmoCount( 0, iAmmoIndex );
		}
	}

	//=========================================
	// Teleport the weapon to the player's hand
	//=========================================
	int iBIndex = -1;
	int iWeaponBoneIndex = -1;

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *hdr = weapon->GetModelPtr();

	if ( playerBoneName != NULL )
	{
		if ( weaponBoneName == NULL )
		{
			weaponBoneName = playerBoneName;
		}
		iBIndex = LookupBone( playerBoneName );
		iWeaponBoneIndex = weapon->LookupBone( weaponBoneName );
	}
	else
	{
		// If I have a hand, set the weapon position to my hand bone position.
		if ( hdr && hdr->numbones() > 0 )
		{
			// Assume bone zero is the root
			for ( iWeaponBoneIndex = 0; iWeaponBoneIndex < hdr->numbones(); ++iWeaponBoneIndex )
			{
				iBIndex = LookupBone( hdr->pBone( iWeaponBoneIndex )->pszName() );
				// Found one!
				if ( iBIndex != -1 )
				{
					break;
				}
			}

			if ( iWeaponBoneIndex == hdr->numbones() )
				return true;

			if ( iBIndex == -1 )
			{
				iBIndex = LookupBone( "ValveBiped.Bip01_R_Hand" );
			}
		}
		else
		{
			iBIndex = LookupBone( "ValveBiped.Bip01_R_Hand" );
		}
	}

	if ( iBIndex != -1 )  
	{
		Vector origin;
		QAngle angles;
		matrix3x4_t transform;

		// Get the transform for the weapon bonetoworldspace in the NPC
		GetBoneTransform( iBIndex, transform );

		// find offset of root bone from origin in local space
		// Make sure we're detached from hierarchy before doing this!!!
		weapon->StopFollowingEntity();
		weapon->SetAbsOrigin( Vector( 0, 0, 0 ) );
		weapon->SetAbsAngles( QAngle( 0, 0, 0 ) );
		weapon->InvalidateBoneCache();
		matrix3x4_t rootLocal;
		weapon->GetBoneTransform( iWeaponBoneIndex, rootLocal );

		// invert it
		matrix3x4_t rootInvLocal;
		MatrixInvert( rootLocal, rootInvLocal );

		matrix3x4_t weaponMatrix;
		ConcatTransforms( transform, rootInvLocal, weaponMatrix );
		MatrixAngles( weaponMatrix, angles, origin );

		weapon->Teleport( &origin, &angles, NULL );

		const float MaxDot = 0.8f;
		const float ExtraTargetHeight = 32.0f;
		Vector throwVelocity;
		if ( recipient && IsASurvivorTeam( recipient->GetTeamNumber() ) )
		{
			target = recipient->GetAbsOrigin() + Vector( 0, 0, recipient->GetViewOffset().z ) + recipient->GetAbsVelocity() * 0.5f;
			if ( (target - GetAbsOrigin()).AsVector2D().IsLengthGreaterThan( 128.0f ) )
			{
				target.z += ExtraTargetHeight;
			}
			throwVelocity = target - origin;
			throwVelocity.NormalizeInPlace();
			if ( throwVelocity.Dot( vForward ) < MaxDot )
			{
				// Don't let his velocity cause you to throw it behind you etc
				target = recipient->GetAbsOrigin() + Vector( 0, 0, recipient->GetViewOffset().z );
				if ( (target - GetAbsOrigin()).AsVector2D().IsLengthGreaterThan( 128.0f ) )
				{
					target.z += ExtraTargetHeight;
				}
				throwVelocity = target - origin;
				throwVelocity.NormalizeInPlace();
			}
			throwVelocity *= forwardScale;
		}
		else
		{
			target = EyePosition() + vForward * forwardScale + Vector( 0, 0, ExtraTargetHeight );
			throwVelocity = target - origin;
		}

		//Have to teleport the physics object as well
		IPhysicsObject *pWeaponPhys = weapon->VPhysicsGetObject();
		if( pWeaponPhys )
		{
			Vector vPos;
			QAngle vAngles;
			pWeaponPhys->GetPosition( &vPos, &vAngles );
			pWeaponPhys->SetPosition( vPos, angles, true );

			AngularImpulse	angImp(0,0,0);
			Vector vecAdd = GetAbsVelocity() + throwVelocity;
			pWeaponPhys->GetVelocity( &vPos, &angImp );	// vPos is a throwaway
			pWeaponPhys->SetVelocity( &vecAdd, &angImp );
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------

bool CTerrorPlayer::Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon )
{
	auto original = [&]() -> bool
	{
	CBaseCombatWeapon *pCurWeapon = GetActiveWeapon();
	if ( pCurWeapon && !pCurWeapon->CanSwitchAwayFrom() )
		return false;

	return BaseClass::Weapon_CanSwitchTo( pWeapon );
	};
	ServerHooks::CEntityEvent event{ this, pWeapon };
	return g_ServerGamePoints.m_Entities.m_WeaponCanSwitchTo.Invoke( original, event ) != 0;
}


//--------------------------------------------------------------------------------------------------------
// Purpose: This is a visibility monitor evaluator. Don't acknowledge that the player sees this spawner
//			if it is offering a weapon that we already have two of. (or have one of and cannot dualie)
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::DualWieldingFilter( CBaseEntity *pWeaponSpawner, CBasePlayer *pViewingPlayer )
{
	CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer(pViewingPlayer);
	CWeaponSpawn *pSpawner = dynamic_cast<CWeaponSpawn*>(pWeaponSpawner); 

	if( !pTerrorPlayer || !pSpawner )
	{
		// This could be a problem. . .
		return false;
	}

	const char *pWeaponName = WeaponIDToClassname( pSpawner->GetWeaponID() );

	if( pWeaponName != NULL ) // Ok to fall through to TRUE otherwise (probably an ammo spawner)
	{
		CTerrorGun *pWeapon = ToTerrorGun( pTerrorPlayer->Weapon_OwnsThisType( pWeaponName ) );

		if ( pWeapon )
		{
			// Player has this weapon. 

			// Don't acknowledge it if the weapon cannot be dual-wielded.
			if( !pWeapon->CanBeDualWielded() )
				return false;

			// Don't acknowledge it if the player is already dual-wielding this type.
			if( pWeapon->IsDualWielding() )
				return false;
		}
		// else fall through because the player doesn't have this weapon (return true)
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
// Purpose: This is a visibility monitor evaluator. Don't acknowledge that the player sees this upgrade
//			if it is offering an upgrade we can't pick up.
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::UpgradedFilter( CBaseEntity *pUpgrade, CBasePlayer *pViewingPlayer )
{
	CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer(pViewingPlayer);
	CBaseUpgradeItem *pUpgradeItem = dynamic_cast<CBaseUpgradeItem*>(pUpgrade);

	if( !pTerrorPlayer || !pUpgradeItem )
	{
		// This could be a problem. . .
		return false;
	}

	if ( pUpgradeItem->HasBeenUsedBySurvivor( pTerrorPlayer->GetCharacter() ) )
	{
		return false;
	}

	CTerrorWeapon *pWeapon = ToTerrorWeapon( pTerrorPlayer->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
	if ( !pWeapon )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
// Give Survivor the upgrade. 
//
// Return true if the upgrade was added, false otherwise.
//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::AddUpgrade( SurvivorUpgradeType upgrade )
{
	const UpgradeInfo *info = GetUpgradeInfo( upgrade );
	if ( !info )
		return false;

	CTerrorWeapon *pWeapon = ToTerrorWeapon( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
	if ( !pWeapon )
	{
		// event so they can show an instructor message
		IGameEvent *event = gameeventmanager->CreateEvent( "upgrade_failed_no_primary" );
		if( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "upgrade", UpgradeToString( upgrade ) );
			gameeventmanager->FireEvent( event );
		}

		return false;
	}

	if ( !pWeapon->AddUpgrade( upgrade ) )
	{
		return false;
	}

	EmitPrivateSound( "Player.AwardUpgrade" );

	// Send the game event.
	IGameEvent *event = gameeventmanager->CreateEvent( "receive_upgrade" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetString( "upgrade", UpgradeToString( upgrade ) );
		gameeventmanager->FireEvent( event );
	}

	if ( info->m_ResponseRulesName )
	{
		// speak a line about how great this upgrade is
		SpeakIfAllowed( "PlayerPickup", SPEECH_PRIORITY_UNINTERRUPTABLE, CFmtStr( "ItemPickedUp:%s", info->m_ResponseRulesName ) );
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::RemoveUpgrade( SurvivorUpgradeType upgrade )
{
	CTerrorWeapon *pWeapon = ToTerrorWeapon( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
	if ( pWeapon )
	{
		pWeapon->RemoveUpgrade( upgrade );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* player used adrenaline, make them go fast
*/
void CTerrorPlayer::OnAdrenalineUsed( float flDuration )
{
	// using adrenaline when already affected, triggers the start again and just extends the duration

	// Set the timer to return to normal
	m_adrenalineTimer.Start( flDuration );
	m_bAdrenalineActive = true;

	GetMusic()->OnAdrenalineStart();

	// m_checkpointAdrenalineUsed++;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateAdrenaline( void )
{
	if ( m_adrenalineTimer.IsElapsed() )
		OnAdrenalineEnd();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnAdrenalineEnd( void )
{
	m_adrenalineTimer.Reset();
	m_bAdrenalineActive = false;

	GetMusic()->OnAdrenalineStop();
}

//--------------------------------------------------------------------------------------------------------
/// turn "biker" "namvet" etc into an entity pointer
CBasePlayer *TerrorGetPlayerPointerFromCharacterName(const char *name)
{
	return CTerrorPlayer::GetPlayerByCharacter(GetCharacterFromName(name));
}



/// A place to stash data that pertains to all the Survivor characters as a group. 
class CSurvivorGroupInfo : public CAutoGameSystemPerFrame
{
public:
	CSurvivorGroupInfo(char const *name) : CAutoGameSystemPerFrame( name )
	{}
	// stuff we might implement but don't need yet:
	/*
	virtual ~CSurvivorGroupInfo(void);
	virtual void Shutdown();
	virtual void LevelInitPreEntity( void );
	*/

	virtual void FrameUpdatePreEntityThink( void );

	//////////// DATA //////////
	// the greatest and smallest time since combat for each character
	float m_fTimeSinceCombatMax, m_fTimeSinceCombatMin;

protected:
	// functors
	class CombatTimeMaxMin
	{
	public:
		float m_max, m_min;

		inline CombatTimeMaxMin() : m_max(0), m_min(FLT_MAX)
		{}

		inline bool operator()( CTerrorPlayer * RESTRICT player )
		{
			float time = player->GetTimeSinceLastCombat();
			m_max = MAX(m_max, time);
			m_min = MIN(m_min, time);
			return true;
		}
	};

};

CSurvivorGroupInfo g_L4DSurvivorGroupInfo( "SurvivorGroupInfo" );

void CSurvivorGroupInfo::FrameUpdatePreEntityThink( void )
{
	// Work out the minimum and maximum combat time.
	CombatTimeMaxMin combattime;
	ForEachSurvivor( combattime );
	m_fTimeSinceCombatMax = combattime.m_max;
	m_fTimeSinceCombatMin = combattime.m_min;
}

float CTerrorPlayer::GetTimeSinceLastCombatForAllSurvivors( bool max )
{
	return max ? g_L4DSurvivorGroupInfo.m_fTimeSinceCombatMax : g_L4DSurvivorGroupInfo.m_fTimeSinceCombatMin;
}

PZStatsType CTerrorPlayer::GetCurrentStats( int type) const 
{
	// The array is declared as: PZStatsType m_currentStats[NUM_SURVIVOR_CHARACTERS+1];
	if ( type > (NUM_SURVIVOR_CHARACTERS+1) )
		type = 0;

	return m_currentStats[type];		
} 

// true if player is running away from character
static bool IsRunningAway( CBaseCombatCharacter * RESTRICT pBot, CTerrorPlayer * RESTRICT pPlayer )
{
	// player's velocity is away (this counts strafing backwards as also running away)
	Vector vel = pPlayer->GetAbsVelocity();
	Vector vBotToPlayerDirection = (pPlayer->GetAbsOrigin() - pBot->GetAbsOrigin()).Normalized();
	float dot = vel.Dot(vBotToPlayerDirection) ;
	// true  if the dot product squared is at least half the length squared (eg, if i'm running within 45 degrees of dead away)
	// and the character is not standing still (at least two feet per second). Doing the math this way saves us a sqrt.
	float velSqr = vel.LengthSqr();
	return ( velSqr > 576.0f && 
			 (dot * dot) > ( velSqr * 0.5f ) );
}

// say speech complaining about being chased if important
#define CHASE_COMPLAINT_INTERVAL 10.0f
#define CHASE_POLL_INTERVAL 1.0f
void CTerrorPlayer::OnPursuedBy( INextBot * RESTRICT pBot ) RESTRICT
{
	Assert( pBot );

	// don't test if too soon
	if ( m_fNextChasePollTime < gpGlobals->curtime )
		return;

	// don't poll again too soon
	m_fNextChasePollTime = gpGlobals->curtime + CHASE_POLL_INTERVAL;

	// if a witch or a tank, yell
	CBaseCombatCharacter * RESTRICT pComBot = pBot->GetEntity();
	if ( !pComBot ) 
		return;

	// don't do the running away checks unless witch or tank,
	// and don't repeat them (hence the nested ifs rather than short circuiting)
	if ( pComBot->IsA(ZOMBIE_WITCH) )
	{
		if ( IsRunningAway( pComBot, this ) )
		{
			SpeakIfAllowed( "ChasedByWitch", SPEECH_PRIORITY_NORMAL );
			m_fNextChasePollTime += CHASE_COMPLAINT_INTERVAL - CHASE_POLL_INTERVAL;
		}
	}
	else if ( pComBot->IsA(ZOMBIE_TANK) )
	{
		if ( IsRunningAway( pComBot, this ) )
		{
			SpeakIfAllowed( "ChasedByTank", SPEECH_PRIORITY_NORMAL );
			m_fNextChasePollTime += CHASE_COMPLAINT_INTERVAL - CHASE_POLL_INTERVAL;
		}
	}

}


//designed to put boss zombies in a displayable state during commentary
void CTerrorPlayer::InputSetCommentaryStatueMode( inputdata_t &inputdata )
{
	Assert( IsInCommentaryMode() );
	if( m_bCommentaryStatueMode != inputdata.value.Bool() )
	{
		m_bCommentaryStatueMode = inputdata.value.Bool();

		if( m_bCommentaryStatueMode )
		{
			AddFlag( FL_FROZEN );
			SetMaxHealth( 1 << 20 );
			SetHealth( 1 << 20 );
		}
		else
		{
			RemoveFlag( FL_FROZEN );
			SetHealth( 1 );
		}
	}
		
}

// Save this off so we can restore it after level transition
void CTerrorPlayer::NoteIdleState( void )
{
	if ( GetTeamNumber() == TEAM_SURVIVOR && !IsAlive() )
	{
		if ( WasIdleWhenTakingOverBot() )
		{
			m_bIdleAfterLevelTransition = true;
		}
		return;
	}

	CBaseEntity *pObserverTarget = GetObserverTarget();
	if ( !pObserverTarget )
		return;

	SurvivorBot *pBot = dynamic_cast< SurvivorBot *>( pObserverTarget );

	if ( !pBot )
		return;

	if ( GetTeamNumber() == TEAM_SPECTATOR )
	{
		m_bIdleAfterLevelTransition = true;
	}
}

// Check if the human had been idle when his bot dies, before he's swapped in
void CTerrorPlayer::NoteIdleStateWhenTakingOverDeadBot( void )
{
	m_bIdleWhenTakingOverBot = ( GetTeamNumber() == TEAM_SPECTATOR );
}

// Set the human's idle state after his bot dies and he's been swapped in
void CTerrorPlayer::ForceIdleStateWhenTakingOverDeadBot( void )
{
	m_bIdleWhenTakingOverBot = true;
}

void CTerrorPlayer::RemoveAmmo( int iCount, int iAmmoIndex )
{
	if ( iAmmoIndex < 0 )
		return;

	int iPreCount = m_iAmmo.Get( iAmmoIndex );

	BaseClass::RemoveAmmo( iCount, iAmmoIndex );

	int iMaxAmmo = GetAmmoDef()->MaxCarry( iAmmoIndex, this );
	if ( iMaxAmmo != INFINITE_AMMO && iMaxAmmo != 1 )
	{
		float flPreChangePercent = (float)( iPreCount ) / (float)iMaxAmmo;
		float flPostChangePercent = (float)( m_iAmmo.Get( iAmmoIndex ) ) / (float)iMaxAmmo;

		if ( flPreChangePercent >= 0.4f && flPostChangePercent < 0.4f )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "total_ammo_below_40" );
			if( event )
			{
				event->SetInt( "userid", GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Returns true if the witch that incapped me still exists, is alive, and 
// is within 15 feet of me. If she took off, I let the bots ignore her in 
// order to help me up. (sjb:bots)
//-----------------------------------------------------------------------------
bool CTerrorPlayer::HasWitchAttacker()
{
	const float flWitchDangerRangeSqr = Square( 15 * 12 );
	return m_hMyWitchAttacker.Get() != NULL && m_hMyWitchAttacker->IsAlive() && m_hMyWitchAttacker->GetAbsOrigin().DistToSqr( GetAbsOrigin() ) < flWitchDangerRangeSqr; 
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CTerrorPlayer::ProhibitJumpingUntil( float flTime )
{
	if( flTime > m_jumpSupressedUntil )
	{
		m_jumpSupressedUntil = flTime;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsOnThirdStrike( void ) const
{
	return ( m_currentReviveCount >= TheDirector->GetSurvivorMaxIncapacitatedCount() );
}


#define TIME_IGNORE_FALL_DAMAGE 10.0

//-----------------------------------------------------------------------------
// Purpose: Prevent the player from taking fall damage for [n] seconds, but
// reset back to taking fall damage after the first impact (so players will be
// hurt if they bounce off what they hit). This is the original behavior.
//-----------------------------------------------------------------------------
void CTerrorPlayer::InputIgnoreFallDamage( inputdata_t &inputdata )
{
	float timeToIgnore = inputdata.value.Float();
	if ( timeToIgnore <= 0.0f )
	{
		timeToIgnore = TIME_IGNORE_FALL_DAMAGE;
	}

	m_flTimeIgnoreFallDamage = gpGlobals->curtime + timeToIgnore;
	m_bIgnoreFallDamageResetAfterImpact = true;
}


//-----------------------------------------------------------------------------
// Purpose: Absolutely prevent the player from taking fall damage for [n] seconds. 
//-----------------------------------------------------------------------------
void CTerrorPlayer::InputIgnoreFallDamageWithoutReset( inputdata_t &inputdata )
{
	float timeToIgnore = inputdata.value.Float();
	if ( timeToIgnore <= 0.0f )
	{
		timeToIgnore = TIME_IGNORE_FALL_DAMAGE;
	}

	m_flTimeIgnoreFallDamage = gpGlobals->curtime + timeToIgnore;
	m_bIgnoreFallDamageResetAfterImpact = false;
}

void CTerrorPlayer::InputEnableLedgeHang( inputdata_t &inputdata )
{
	m_bEnableLedgeHang = true;
}

void CTerrorPlayer::InputDisableLedgeHang( inputdata_t &inputdata )
{
	m_bEnableLedgeHang = false;
}


extern void SpeakResponseConceptFromEntityIO( CBaseEntity *pSpeaker, CAI_Expresser *pExpresser, inputdata_t inputdata );

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputSpeakResponseConcept( inputdata_t &inputdata )
{
	return SpeakResponseConceptFromEntityIO( this, GetExpresser(), inputdata );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputTeleportToSurvivorPosition( inputdata_t &inputdata )
{
	CSurvivorPosition *pPosition = dynamic_cast< CSurvivorPosition * >( gEntList.FindEntityByName( NULL, inputdata.value.StringID() ) );
	if ( !pPosition )
		return;

	SetPlayerPositionEntity( pPosition );

	// Start up any custom animation sequences for the intro
	if ( pPosition->GetSurvivorIntroSequence() )
	{
		int nSeq = LookupSequence( pPosition->GetSurvivorIntroSequence() );
		if ( nSeq != -1 )
		{
			GetPlayerAnimState()->SetCustomSequence( nSeq );
		}
	}
	else if ( pPosition->GetSurvivorConcept() )
	{
		// play this response rules concept
		SpeakIfAllowed( pPosition->GetSurvivorConcept(), SPEECH_PRIORITY_UNINTERRUPTABLE );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputReleaseFromSurvivorPosition( inputdata_t &inputdata )
{
	SetPlayerPositionEntity( NULL );
	GetPlayerAnimState()->CancelCustomSequence();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputSetGlowEnabled( inputdata_t &inputdata )
{
	m_bSurvivorGlowEnabled = inputdata.value.Bool();
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::InputRemoveWeaponUpgrades( inputdata_t &inputdata )
{
	CTerrorWeapon *pWeapon = ToTerrorWeapon( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
	if ( pWeapon )
	{
		pWeapon->RemoveAllUpgrades();
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::FireChallengeModeExplanationEvents( void )
{
	if ( sv_disable_glow_survivors.GetBool() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_survivor_glows_disabled" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	if ( sv_disable_glow_faritems.GetBool() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_item_glows_disabled" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	if ( RescueDisabled.GetBool() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_rescue_disabled" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	if ( ZombieNonHeadDamageFactorMultiplier.GetFloat() < 1.0 )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_bodyshots_reduced" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	if ( ZombieWitchAlwaysKills.GetBool() && GetDifficulty() != DIFFICULTY_EASY )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "explain_witch_instant_kill" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
}


#if !defined(NO_STEAM)
//-----------------------------------------------------------------------------
// Purpose: Called when Steam tells us whether a player has an achievement
//-----------------------------------------------------------------------------
void CTerrorPlayer::OnGSClientAchievementStatusResponse( GSClientAchievementStatus_t *pResponse )
{
}
#endif

void CTerrorPlayer::ForceChangeTeam( int iTeamNum )
{
	engine->ClientCommand( edict(), "%s", CFmtStr( "jointeam %s\n", GetTeamName( iTeamNum ) ).Access() );
}

void CTerrorPlayer::UpdateActiveSet( CNavArea * enteredArea, CNavArea * leftArea )
{
	// update our personal active area set
	if ( enteredArea && IsAlive() && IsOnASurvivorTeam() )
	{
		VPROF( "CTerrorPlayer::OnNavAreaChanged -- UpdateActiveSet" );
		// build new AAS
		int nActiveAreas = m_activeSet.Count();
		TerrorNavArea::MakeNewTerrorMarker();
		CollectActiveAreas collect( this );
		SearchSurroundingAreas( enteredArea, enteredArea->GetCenter(), collect, TheZombieManager->GetZombieSpawnRange(), INCLUDE_INCOMING_CONNECTIONS );
		collect.ProcessFoundAreas();

		// any areas that were not marked by SearchSurroundingAreas have left our active set
		for ( int i = nActiveAreas - 1; i >= 0; --i  )
		{
			TerrorNavArea *oldArea = (TerrorNavArea *)m_activeSet[ i ];

			if ( !oldArea->IsTerrorMarked() )
			{
				// unmarked - this area is no longer in our active area set
				m_activeSet.FastRemove( i );
				oldArea->OnLeaveActiveSet( GetCharacter() );

				if ( developer.GetInt() > 2 )
				{
					DevMsg( "%s: area %d left AAS\n", GetPlayerName(), oldArea->GetID() );
				}
			}
		}

		// clear visibility based on old area
		if ( leftArea )
		{
			ClearVisibility clear( this );
			((TerrorNavArea *)leftArea)->ForAllVisibleAreas( clear );
		}

		// set visibility based on new area
		SetVisibility set( this, (TerrorNavArea *)enteredArea );
		((TerrorNavArea *)enteredArea)->ForAllVisibleAreas( set );
		m_exposedArea = set.m_exposedArea;

		if ( developer.GetInt() > 2 )
		{
			DevMsg( "%3.2f: AAS newly exposed area = %3.2f , %3.2f\n", gpGlobals->curtime, m_exposedArea, set.m_exposedArea);
		}

		if ( set.m_exposedArea > MusicLargeAreaRevealThreshold.GetFloat() )
		{
			// we just revealed a large area - trigger music cue
			m_music.OnLargeAreaRevealed();
		}

	}
	else if ( enteredArea == NULL )
	{
		VPROF( "CTerrorPlayer::OnNavAreaChanged -- Outside Mesg" );

		// left the nav mesh - make sure all flags are cleared
		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
			if ( area->IsInActiveSet( GetCharacter() ) )
			{
				area->OnLeaveActiveSet( GetCharacter() );
			}

			area->ClearSurvivorPotentialVisibility( GetCharacter() );
			area->ClearSurvivorCompleteVisibility( GetCharacter() );
		}

		m_activeSet.RemoveAll();
	}
}

void CTerrorPlayer::OnRoundStart( void )
{
	sm_fNextRemarkPollTime = 0;
	sm_nNextRemarkPollCharacter = FIRST_L4D2_SURVIVOR;
}

// Calculate our dps from common attacks over the last time period, ex
void CTerrorPlayer::UpdateCommonDPSMeter( void )
{
	float flWindowDuration = common_dps_window.GetFloat();

	if ( flWindowDuration > 0 )
	{
		float flTotalDamage = 0.0f;

		for ( int i = m_infectedDamageEvent.Count()-1; i >= 0 ; i-- )
		{
			// Retire old events
			if ( m_infectedDamageEvent.Element( i ).flTime < ( gpGlobals->curtime - flWindowDuration ) )
			{
				m_infectedDamageEvent.Remove( i );
			}
			else
			{
				flTotalDamage += m_infectedDamageEvent.Element( i ).flDamage;
			}
		}

		m_flPreviousFrameCommonDPS = flTotalDamage / flWindowDuration;

		if ( common_dps_spew.GetInt() == entindex() )
		{
			DevMsg( "common dps  = %.2f\n", m_flPreviousFrameCommonDPS );
		}
	}		
	else
	{
		m_flPreviousFrameCommonDPS = 0.0f;
	}
}

void CTerrorPlayer::TraceForBuildableButtonUseEnt( void )
{
	CBaseEntity *pEnt = FindUseEntity();
	if ( pEnt && pEnt->m_hScriptUseTarget )
	{
		// UGH! Hackathon continues. This will all go away when we can replace
		// it with a scriptable mod-specific UI. 
		m_hBuildableButtonUseEnt = pEnt;
	}
	else
	{
		m_hBuildableButtonUseEnt.Set( NULL );
	}
}


LINK_ENTITY_TO_CLASS( survivor_death_model, CSurvivorDeathModel );

IMPLEMENT_SERVERCLASS_ST( CSurvivorDeathModel, DT_SurvivorDeathModel )
	SendPropInt( SENDINFO(m_nCharacterType) ),
END_SEND_TABLE()

//BEGIN_DATADESC( CSurvivorDeathModel )
//END_DATADESC()

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CSurvivorDeathModel )

	DEFINE_INPUTFUNC( FIELD_VOID, "Shock", InputShock ),	

END_DATADESC()

CUtlVector< CSurvivorDeathModel * > g_DeadSurvivors;

CSurvivorDeathModel::CSurvivorDeathModel()
{
	g_DeadSurvivors.AddToTail( this );
}

CSurvivorDeathModel::~CSurvivorDeathModel()
{
	g_DeadSurvivors.FindAndRemove( this );
}

CSurvivorDeathModel *CSurvivorDeathModel::Create( CTerrorPlayer *pPlayer )
{
	if ( !pPlayer )
		return NULL;

	CSurvivorDeathModel *pDeathModel = (CSurvivorDeathModel *)CBaseEntity::Create( "survivor_death_model", pPlayer->GetAbsOrigin(), pPlayer->GetAbsAngles(), NULL );

	if ( pDeathModel )
	{
		pDeathModel->SetPlayer( pPlayer );
		pDeathModel->SetModelIndex( pPlayer->GetModelIndex() );
		int sequence = pDeathModel->SelectWeightedSequence( pPlayer->IsIncapacitated() ? ACT_DIE_INCAP : ACT_DIE_STANDING );
		pDeathModel->SetSequence( sequence );
		pDeathModel->SetPlaybackRate( 1.0f );
		pDeathModel->Init();

		VisibilityMonitor_AddEntity( pDeathModel, 400.0f /* WEAPON_VISIBILITY_RANGE */, &CSurvivorDeathModel::VisibilityMonitorCallback, NULL );
	}

	return pDeathModel;
}

//--------------------------------------------------------------------------------------------------------
// Purpose: Generate a specific game event to send the user id of the dead player represented by a survivor death model
//--------------------------------------------------------------------------------------------------------
bool CSurvivorDeathModel::VisibilityMonitorCallback( CBaseEntity *pEntity, CBasePlayer *pViewingPlayer )
{
	CSurvivorDeathModel *pDeathModel = dynamic_cast< CSurvivorDeathModel * > ( pEntity );
	if ( !pEntity )
		return false;

	IGameEvent *event = gameeventmanager->CreateEvent( "dead_survivor_visible" );
	if ( event )
	{
		event->SetInt( "userid", pViewingPlayer->GetUserID() );
		event->SetInt( "subject", pEntity->entindex() );
		CTerrorPlayer *pDeadPlayer = pDeathModel->GetPlayer();
		event->SetInt( "deadplayer", ( pDeadPlayer ) ? pDeadPlayer->GetUserID() : 0 );

		gameeventmanager->FireEvent( event );
	}

	return true; // fire the generic event as well
}

// Animation event in the defib process - do some effects
void CSurvivorDeathModel::InputShock( inputdata_t &inputdata )
{
	DispatchParticleEffect( "item_defibrillator_body", PATTACH_ABSORIGIN, this );

	EntityMessageBegin( this );
		WRITE_BYTE( 0 );
	MessageEnd();
}

void CSurvivorDeathModel::SetPlayer( CTerrorPlayer *pPlayer ) 
{ 
	if ( pPlayer == NULL )
		return;

	m_nCharacterType = pPlayer->GetCharacter();
}
