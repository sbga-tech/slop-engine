// ClientTerrorPlayer.cpp
// Client-side player class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.


#include "cbase.h"
#include "clientterrorplayer.h"
#include "c_sceneentity.h"

#include "terrorshared.h"
#include "terroractivities.h"
#include "c_fire_smoke.h"
#include "weapons/painpills.h"
#include "abilities/baseability.h"
#include "weapons/terrorgun.h"
#include "hud/radialmenu.h"
#include "shaderapi/ishaderapi.h"
#include "vprof.h"
#include "r_efx.h"
#include "dlight.h"
#include "ieffects.h"
#include "input.h"
#include "datacache/imdlcache.h"
#include "cl_animevent.h"
#include "eventlist.h"
#include "clientmusic.h"
#include "weapons/terrorweapon.h"
#include "debugoverlay_shared.h"
#include "weapons/mountedgunclient.h"
#include "tutorclient.h"
#include "model_types.h"
#include "abilities/tongue.h"
#include "c_func_elevator.h"
#include "terrorclientmode.h"
#include "scenefilecache/iscenefilecache.h"
#include "networkstringtable_clientdll.h"
#include "choreoevent.h"
#include "iviewrender.h"
#include "in_buttons.h"
#include "terrorgamemovement.h"
#include "cdll_bounded_cvars.h"
#include "iviewrender_beams.h"
#include "clientterrorplayerresource.h"
#include "vgui/ilocalize.h"
#include "buy_presets/buy_presets.h"
#include "ammodef.h"
#include "terrorclient.h"
#include "terrorviewmodel.h"
#include "collisionutils.h"
#include "c_team.h"
#include "renderparm.h"
#include "sharedfunctorutils.h"
#include "playercollector.h"
#include "fx_impact.h"	// for test tank hitting wall code
#include "coordsize.h"
#include "terrorgamerules.h"
#include "mathlib/mathlib.h"
#include "voice_status.h"
#include "prediction.h"
#include "clientsurvivorrescue.h"
#include "weapons/carriedprop.h"
#include "ienginevgui.h"
#include "vgui_int.h"

#include <ctype.h>

#ifdef IS_WINDOWS_PC
#include "steam/steamclientpublic.h"
#include "steam/steam_api.h"
#endif

#include "matchmaking/imatchframework.h"
#include "matchmaking/mm_helpers.h"

#include "matchmaking/left4dead/imatchext_l4d.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "flashlighteffect.h"
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
static void FOVChangeCallback( IConVar *var, const char *pOldValue, float flOldValue )
{
	float val = ( ( ConVar * )var )->GetFloat();
	DevMsg( "debugfov: Changing cl_fov from %f to %f\n", flOldValue, val );
}

ConVar spec_cinematic( "spec_cinematic", "0", FCVAR_ARCHIVE | FCVAR_USERINFO );
ConVar cl_fov( "cl_fov", "90", FCVAR_DEVELOPMENTONLY, "Client-side fov control that is global for all splitscreen players on this machine.  This gets overriden via splitscreen_config.txt for splitscreen.", FOVChangeCallback );
extern ConVar spec_chasedistance;
extern ConVar fov_desired;

ConVar HealViewChangeDuration( "first_aid_kit_view_duration", "0.5", FCVAR_NONE, "time it takes to rotate the view when healing others", true, 0.1f, true, 2.0f );

extern ConVar SurvivorReviveContinuousFire;
extern ConVar SurvivorReviveAfterDrag;
extern ConVar SurvivorDragContinuousFire;
ConVar SurvivorExpressions( "survivor_expressions", "1" );
ConVar SurvivorExpressionsAnger( "survivor_expressions_anger", "-1" );
ConVar SurvivorExpressionsFear( "survivor_expressions_fear", "-1" );
ConVar ZombieFrustration( "z_frustration", "1", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieInfectedFlashlightFOV( "r_flashlightinfectedfov", "90" );
ConVar ZombieInfectedFlashlightFarZ( "r_flashlightinfectedfar", "750" );
ConVar ZombieInfectedFlashlightLinearAtten( "r_flashlightinfectedlinear", "100" );
ConVar ZombieInfectedFlashlightTexture( "r_flashlightinfectedtexture", "effects/flashlight001_infected", FCVAR_CHEAT );
#ifdef _X360 //tmauer
ConVar ZombieInfectedFlashlightShadows( "r_flashlightinfectedshadows", "1" );
#else
ConVar ZombieInfectedFlashlightShadows( "r_flashlightinfectedshadows", "0" );
#endif
ConVar SurvivorITFadeOutInterval( "survivor_it_fade_out_interval", "2" );
ConVar SurvivorITFadeInInterval( "survivor_it_fade_in_interval", "0.2" );
extern ConVar SurvivorItDuration;
extern ConVar NextBotStop;

extern ConVar cl_colorblind;

//--------------------------------------------------------------------------------------------------------
ConVar SurvivorVisionDelay( "cl_glow_los_delay", "0.0", FCVAR_REPLICATED | FCVAR_CHEAT, "Time out of sight before a survivor friend shows up through a wall to a survivor.");
ConVar SurvivorVisionFadeInTime( "cl_glow_los_fade_in_time", "0.5", FCVAR_REPLICATED | FCVAR_CHEAT, "Time after cl_glow_los_delay before a survivor friend shows up fully through wall.");
ConVar SurvivorVisionFadeOutTime( "cl_glow_los_fade_out_time", "0.5", FCVAR_REPLICATED | FCVAR_CHEAT, "Time after cl_glow_los_delay before a survivor friend goes away");
ConVar GlowBrightness( "cl_glow_brightness", "1", FCVAR_CHEAT, "Brightness of player halos" );
ConVar GlowForce( "cl_glow_force", "255", FCVAR_CHEAT, "Forces glows on" );

ConVar AbilityGlowRed( "cl_glow_ability_r", "1.0", FCVAR_RELEASE, "Color of ability glow" );
ConVar AbilityGlowGreen( "cl_glow_ability_g", "0.0", FCVAR_RELEASE, "Color of ability glow" );
ConVar AbilityGlowBlue( "cl_glow_ability_b", "0.0", FCVAR_RELEASE, "Color of ability glow" );
ConVar AbilityGlowColorBlindRed( "cl_glow_ability_colorblind_r", "0.3", FCVAR_RELEASE, "Color of ability glow" );
ConVar AbilityGlowColorBlindGreen( "cl_glow_ability_colorblind_g", "1.0", FCVAR_RELEASE, "Color of ability glow" );
ConVar AbilityGlowColorBlindBlue( "cl_glow_ability_colorblind_b", "1.0", FCVAR_RELEASE, "Color of ability glow" );

ConVar InfectedGlowRed( "cl_glow_infected_r", "0.3", FCVAR_RELEASE, "Color of infected glow" );
ConVar InfectedGlowGreen( "cl_glow_infected_g", "0.4", FCVAR_RELEASE, "Color of infected glow" );
ConVar InfectedGlowBlue( "cl_glow_infected_b", "1.0", FCVAR_RELEASE, "Color of infected glow" );

ConVar InfectedGhostGlowRed( "cl_glow_ghost_infected_r", "0.3", FCVAR_RELEASE, "Color of infected ghost glow" );
ConVar InfectedGhostGlowGreen( "cl_glow_ghost_infected_g", "0.4", FCVAR_RELEASE, "Color of infected ghost glow" );
ConVar InfectedGhostGlowBlue( "cl_glow_ghost_infected_b", "1.0", FCVAR_RELEASE, "Color of infected ghost glow" );

ConVar InfectedVomitVictimRed( "cl_glow_infected_vomit_r", "0.79", FCVAR_RELEASE, "Color the PZs see the IT victim glow" );
ConVar InfectedVomitVictimGreen( "cl_glow_infected_vomit_g", "0.07", FCVAR_RELEASE, "Color the PZs see the IT victim glow" );
ConVar InfectedVomitVictimBlue( "cl_glow_infected_vomit_b", "0.72", FCVAR_RELEASE, "Color the PZs see the IT victim glow" );

ConVar SurvivorGlowRed( "cl_glow_survivor_r", "0.3", FCVAR_RELEASE, "Color of survivor team mate glow" );
ConVar SurvivorGlowGreen( "cl_glow_survivor_g", "0.4", FCVAR_RELEASE, "Color of survivor team mate glow" );
ConVar SurvivorGlowBlue( "cl_glow_survivor_b", "1.0", FCVAR_RELEASE, "Color of survivor team mate glow" );

ConVar SurvivorHurtGlowRed( "cl_glow_survivor_hurt_r", "1.0", FCVAR_RELEASE, "Color of survivor team mate glow when incapacitated" );
ConVar SurvivorHurtGlowGreen( "cl_glow_survivor_hurt_g", "0.4", FCVAR_RELEASE, "Color of survivor team mate glow when incapacitated" );
ConVar SurvivorHurtGlowBlue( "cl_glow_survivor_hurt_b", "0.0", FCVAR_RELEASE, "Color of survivor team mate glow when incapacitated" );

ConVar SurvivorVomitVictimRed( "cl_glow_survivor_vomit_r", "1.0", FCVAR_RELEASE, "Color the Survivors see the IT victim glow" );
ConVar SurvivorVomitVictimGreen( "cl_glow_survivor_vomit_g", "0.4", FCVAR_RELEASE, "Color the Survivors see the IT victim glow" );
ConVar SurvivorVomitVictimBlue( "cl_glow_survivor_vomit_b", "0.0", FCVAR_RELEASE, "Color the Survivors see the IT victim glow" );

ConVar SurvivorHealthBleedPulse( "cl_glow_survivor_health_bleed_pulse", "1", FCVAR_RELEASE, "Controls the survivors glow pulse when they are bleeding out a health buffer", true, 0, true, 1 );
ConVar SurvivorHealthBleedPulseSpeed( "cl_glow_survivor_health_bleed_pulse_speed", "10", FCVAR_RELEASE, "Controls the survivors glow pulse when they are bleeding out a health buffer", true, 0, true, 100 );
ConVar SurvivorHealthBleedPulseAmount( "cl_glow_survivor_health_bleed_pulse_amount", "0.3", FCVAR_RELEASE, "Controls the survivors glow pulse when they are bleeding out a health buffer", true, 0, true, 1 );
ConVar SurvivorHealthGlowIncludeBuffer( "cl_glow_survivor_health_include_buffer", "1", FCVAR_RELEASE, "Include temp health buffer when displaying survivor health", true, 0, true, 1 );

ConVar SurvivorHealthCritRed( "cl_glow_survivor_health_crit_r", "0.63", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );
ConVar SurvivorHealthCritGreen( "cl_glow_survivor_health_crit_g", "0.098", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );
ConVar SurvivorHealthCritBlue( "cl_glow_survivor_health_crit_b", "0.098", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );
ConVar SurvivorHealthCritColorBlindRed( "cl_glow_survivor_health_crit_colorblind_r", "0.047", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );
ConVar SurvivorHealthCritColorBlindGreen( "cl_glow_survivor_health_crit_colorblind_g", "0.807", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );
ConVar SurvivorHealthCritColorBlindBlue( "cl_glow_survivor_health_crit_colorblind_b", "0.807", FCVAR_RELEASE, "Color the Infected see Survivors when their health is critical" );

ConVar SurvivorHealthLowRed( "cl_glow_survivor_health_low_r", "0.70", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );
ConVar SurvivorHealthLowGreen( "cl_glow_survivor_health_low_g", "0.25", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );
ConVar SurvivorHealthLowBlue( "cl_glow_survivor_health_low_b", "0.0", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );
ConVar SurvivorHealthLowColorBlindRed( "cl_glow_survivor_health_low_colorblind_r", "0.047", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );
ConVar SurvivorHealthLowColorBlindGreen( "cl_glow_survivor_health_low_colorblind_g", "0.807", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );
ConVar SurvivorHealthLowColorBlindBlue( "cl_glow_survivor_health_low_colorblind_b", "0.807", FCVAR_RELEASE, "Color the Infected see Survivors when their health is low" );

ConVar SurvivorHealthMediumRed( "cl_glow_survivor_health_med_r", "0.59", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );
ConVar SurvivorHealthMediumGreen( "cl_glow_survivor_health_med_g", "0.48", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );
ConVar SurvivorHealthMediumBlue( "cl_glow_survivor_health_med_b", "0.032", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );
ConVar SurvivorHealthMediumColorBlindRed( "cl_glow_survivor_health_med_colorblind_r", "0.694", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );
ConVar SurvivorHealthMediumColorBlindGreen( "cl_glow_survivor_health_med_colorblind_g", "0.573", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );
ConVar SurvivorHealthMediumColorBlindBlue( "cl_glow_survivor_health_med_colorblind_b", "0.098", FCVAR_RELEASE, "Color the Infected see Survivors when their health is medium" );

ConVar SurvivorHealthHighRed( "cl_glow_survivor_health_high_r", "0.039", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );
ConVar SurvivorHealthHighGreen( "cl_glow_survivor_health_high_g", "0.69", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );
ConVar SurvivorHealthHighBlue( "cl_glow_survivor_health_high_b", "0.196", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );
ConVar SurvivorHealthHighColorBlindRed( "cl_glow_survivor_health_high_colorblind_r", "0.047", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );
ConVar SurvivorHealthHighColorBlindGreen( "cl_glow_survivor_health_high_colorblind_g", "0.694", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );
ConVar SurvivorHealthHighColorBlindBlue( "cl_glow_survivor_health_high_colorblind_b", "0.392", FCVAR_RELEASE, "Color the Infected see Survivors when their health is high" );

extern ConVar ItemGlowRed;
extern ConVar ItemGlowGreen;
extern ConVar ItemGlowBlue;

extern ConVar FarItemGlowRed;
extern ConVar FarItemGlowGreen;
extern ConVar FarItemGlowBlue;

extern ConVar ZombieNoiseLevelHoldTime;
extern ConVar ZombieNoiseLevelFadeRate;
extern ConVar ZombieLungeAttackDelay;
extern ConVar SurvivorIncapRoll;

ConVar SurvivorAutoLookVocalizationDelay( "survivor_autolook_voc_delay", "1", FCVAR_CHEAT, "After staring an object for this many seconds, a survivor will say a smartlook concept for it if available." );

ConVar cl_glow_range_exp( "cl_glow_range_exp", "1.0" );
ConVar cl_glow_range_start( "cl_glow_range_start", "100" );
ConVar cl_glow_range_end( "cl_glow_range_end", "1500" );

ConVar r_draw_flashlight_3rd_person( "r_draw_flashlight_3rd_person", "1", 0, "Draw flashlight beams for other players" );
ConVar r_flashlight_3rd_person_range( "r_flashlight_3rd_person_range", "60", 0, "Distance to draw flashlight beams for other players" );

ConVar r_draw_lasersight_1st_person( "r_draw_lasersight_1st_person", "1", 0, "Draw laser sight for the local player" );
ConVar r_draw_lasersight_3rd_person( "r_draw_lasersight_3rd_person", "1", 0, "Draw laser sights for other players" );

extern ConVar SurvivorLimpHealth;
extern ConVar SurvivorLedgeGrabHealth;

ConVar LookAtPlayer( "cl_viewtarget_player", "0", FCVAR_CHEAT, "Lock 3rd person spec looking into target's eyes" );
ConVar LookAtOffset( "cl_viewtarget_offset", "0", FCVAR_CHEAT );
ConVar LookAtDebug( "cl_viewtarget_debug", "0", FCVAR_CHEAT );
ConVar spec_lockedchasecam( "spec_lockedchasecam", "1", FCVAR_NONE, "Spectator chase camera centers behind the spectated player" );
ConVar spec_lockedchasecam_center_speed( "spec_lockedchasecam_center_speed", "1.5", FCVAR_NONE, "Controls rate that camera is centered on the target", true, 0.01f, false, 0.0f );
ConVar spec_lockedchasecam_yaw( "spec_lockedchasecam_yaw", "15", FCVAR_NONE );
ConVar spec_lockedchasecam_pitch( "spec_lockedchasecam_pitch", "15", FCVAR_NONE );
ConVar spec_lockedchasecam_delay( "spec_lockedchasecam_delay", "3", FCVAR_NONE, "Locked chasecam doesn't auto-center this many seconds after mouse movement" );
ConVar spec_keep_team_glows( "spec_keep_team_glows", "1", FCVAR_CHEAT, "Use team glows even when spectating in vs mode" );
ConVar spec_keep_team_cc( "spec_keep_team_cc", "1", FCVAR_CHEAT, "Use team color correction even when spectating in vs mode" );

ConVar SpecCloseUpRange( "spec_closeup_range", "10", FCVAR_NONE, "Range at which we framing the head of our subject" );
ConVar SpecLongShotRange( "spec_longshot_range", "75", FCVAR_NONE, "Range at which we framing the whole body of our subject" );
ConVar SpecMaxTrackingError( "spec_max_tracking_error", "1000" );
ConVar SpecTrackingPower( "spec_tracking_power", "5" );

extern ConVar r_flashlightoffsetx;
extern ConVar r_flashlightoffsety;
extern ConVar r_flashlightoffsetz;
ConVar r_flashlightoffsetright_low( "r_flashlightoffsetright_low", "10.0", FCVAR_CHEAT );
ConVar r_flashlightoffsetup_low( "r_flashlightoffsetup_low", "-16.0", FCVAR_CHEAT );
ConVar r_flashlightoffsetforward_low( "r_flashlightoffsetforward_low", "0.0", FCVAR_CHEAT );

ConVar r_flashlight_attach_to_viewmodel ( "r_flashlight_attach_to_viewmodel", "1", FCVAR_CHEAT, "Attach the flashlight effect to the viewmodel" );

ConVar TeammateInFocusEnabled( "survivor_teammatefocus_enabled", "0", FCVAR_NONE, "Enable or disable focusing on teammates via the use key" );
ConVar TeammateInFocusSpeed( "survivor_teammatefocus_speed", "10.0", FCVAR_NONE, "Scalar speed for locking on a teammate in focus", true, 0.0f, true, 30.0f );
ConVar TeammateInFocusStickyness( "survivor_teammatefocus_stickyness", IsX360() ? "1" : "5", FCVAR_NONE, "Amount the look controller must move before unlocking a teammate in focus" );

ConVar cl_use_update_interval( "cl_use_update_interval", ".2", FCVAR_CHEAT, "Time between use target updates" );

ConVar z_jockey_attach_delay( "z_jockey_attach_delay", "0.2", FCVAR_CHEAT, "Time between hitting a player and visually attaching" );

extern ConVar ZombieNoiseLevelMax;

extern IGameMovement *g_pGameMovement;

#define L4D_FACIALIDLE_TIME		30.0f

// Test concommand for wind/tree sway. Couldn't think of a better way to put it.
// Will move it out of this file when we figure out how the weather control will be implemented.
CON_COMMAND( z_wind_dir, "sets wind direction and strength" )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	if ( args.ArgC() == 3 )
	{
		Vector windDir;
		windDir.x = V_atof( args.Arg( 1 ) );
		windDir.y = V_atof( args.Arg( 2 ) );
		windDir.z = 0;
		pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_WIND_DIRECTION, windDir );
	}
}

// Test concommand for 2D skybox fog. Couldn't think of a better way to put it.
// Will move it out of this file when we figure out how the weather control will be implemented.
CON_COMMAND( r_skyboxfogfactor, "Lerp between 2D skybox rendering and fog color.  0.0 means regular 2D skybox rendering, 1.0 is fully fog color." )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	if ( args.ArgC() == 2 )
	{
		float flFogFactor = V_atof( args.Arg( 1 ) );
		pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_L4D2_2D_SKYBOX_FOG_FACTOR, flFogFactor );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
 * Quick and dirty camera control system for grabbing PR movies
 */

class CameraSpot
{
public:
	Vector m_pos;
	QAngle m_angles;
};

static CUtlVector< CameraSpot > FlyKeyframeVector;
static CameraSpot FlyCamera;
static bool IsFlying = false;
static int FlyIndex = -1;
static float FlyInterp = 0.0f;

ConVar FlySpeed( "fly_speed", "200" );

void CC_FlyAddKeyframe( const CCommand &args )
{
	CBasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( player )
	{
		CameraSpot spot;
		spot.m_pos = player->EyePosition();
		spot.m_angles = player->EyeAngles();

		FlyKeyframeVector.AddToTail( spot );

		NDebugOverlay::Axis( spot.m_pos, spot.m_angles, 20.0f, true, 5.0f );
	}
}
ConCommand FlyAddKeyframe( "fly_add_keyframe", CC_FlyAddKeyframe );


void CC_FlyClearAllKeyframes( const CCommand &args )
{
	FlyKeyframeVector.RemoveAll();
}
ConCommand FlyClearAllKeyframes( "fly_clear_all_keyframes", CC_FlyClearAllKeyframes );


void CC_FlyStart( const CCommand &args )
{
	IsFlying = true;
	FlyIndex = -1;
}
ConCommand FlyStart( "fly_start", CC_FlyStart );


void CC_FlyShowPath( const CCommand &args )
{
	if ( FlyKeyframeVector.Count() > 0 )
	{
		int i;
		for( i=0; i<FlyKeyframeVector.Count()-1; ++i )
		{
			NDebugOverlay::Axis( FlyKeyframeVector[i].m_pos, FlyKeyframeVector[i].m_angles, 20.0f, true, 999999.9f );
			NDebugOverlay::Line( FlyKeyframeVector[i].m_pos, FlyKeyframeVector[i+1].m_pos, 0, 255, 0, true, 99999.9f );
		}
		NDebugOverlay::Axis( FlyKeyframeVector[i].m_pos, FlyKeyframeVector[i].m_angles, 20.0f, true, 999999.9f );
	}
}
ConCommand FlyShowPath( "fly_show_path", CC_FlyShowPath );



//--------------------------------------------------------------------------------------------------------
BEGIN_RECV_TABLE_NOBASE( C_TerrorPlayer, DT_TerrorLocalPlayerExclusive )
	RecvPropVector( RECVINFO( m_shoveForce ) ),
	RecvPropBool( RECVINFO( m_airMovementRestricted ) ),
	RecvPropDataTable( RECVINFO_DT( m_stunTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropBool( RECVINFO( m_isInMissionStartArea ) ),
	RecvPropBool( RECVINFO( m_isCulling ) ),
	RecvPropBool( RECVINFO( m_isRelocating ) ),
	RecvPropEHandle( RECVINFO( m_pushEntity ) ),
	RecvPropFloat( RECVINFO( m_pushDistance ) ),
	RecvPropInt( RECVINFO( m_ghostSpawnState ) ),
	RecvPropInt( RECVINFO( m_ghostSpawnClockMaxDelay ) ),
	RecvPropInt( RECVINFO( m_ghostSpawnClockCurrentDelay ) ),
	RecvPropFloat( RECVINFO( m_flNextShoveTime ) ),
	RecvPropInt( RECVINFO( m_iShovePenalty ) ),
	RecvPropEHandle( RECVINFO( m_dragTarget ) ),
	RecvPropVector( RECVINFO( m_lineOfScrimmagePos ) ),
	RecvPropQAngles( RECVINFO( m_lineOfScrimmageAngle ) ),
	RecvPropVector( RECVINFO( m_rearLineOfScrimmagePos ) ),
	RecvPropQAngles( RECVINFO( m_rearLineOfScrimmageAngle ) ),
	RecvPropVector( RECVINFO( m_scrimmageSphereCenter ) ),
	RecvPropFloat( RECVINFO( m_scrimmageSphereInitialRadius ) ),
	RecvPropFloat( RECVINFO( m_scrimmageStartTime ) ),
	RecvPropFloat( RECVINFO( m_survivorsLineOfScrimmageDistance ) ),
	RecvPropBool( RECVINFO( m_isAutoCrouchEnabled ) ),
	RecvPropDataTable( RECVINFO_DT( m_autoCrouchTimer ), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropArray(RecvPropQAngles(RECVINFO(m_yardLineAngles[0])), m_yardLineAngles),
	RecvPropArray(RecvPropVector(RECVINFO(m_yardLinePos[0])), m_yardLinePos),
	RecvPropDataTable( RECVINFO_DT( m_noAvoidanceTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropTime( RECVINFO( m_TimeForceExternalView ) ),
	RecvPropInt( RECVINFO( m_nVariantType ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void RecvProxy_ZombieState( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_TerrorPlayer *pPlayerData = (C_TerrorPlayer *) pStruct;

	if ( !C_BasePlayer::IsLocalPlayer( pPlayerData ) )
		return;

	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pPlayerData );
	pPlayerData->SetClassState((ZombieClassStateType)pData->m_Value.m_Int);
}


//--------------------------------------------------------------------------------------------------------
extern void RecvProxy_Sequence( const CRecvProxyData *pData, void *pStruct, void *pOut );

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnPreDataChanged( DataUpdateType_t updateType )
{
	m_oldFireLayerSequence = m_fireLayerSequence;
	m_oldReloadLayerSequence = m_reloadLayerSequence;
	m_oldReloadAltLayerSequence = m_reloadAltLayerSequence;
	m_oldGrenadeLayerSequence = m_grenadeLayerSequence;
	m_oldFlinchLayerSequence = m_flinchLayerSequence;
	m_oldFidgetLayerSequence = m_fidgetLayerSequence;

	m_oldFireLayerStartTime = m_fireLayerStartTime;
	m_oldReloadLayerStartTime = m_reloadLayerStartTime;
	m_oldReloadAltLayerStartTime = m_reloadAltLayerStartTime;
	m_oldGrenadeLayerStartTime = m_grenadeLayerStartTime;
	m_oldFlinchLayerStartTime = m_flinchLayerStartTime;
	m_oldFidgetLayerStartTime = m_fidgetLayerStartTime;

	for ( int i = 0; i < GESTURE_SLOT_COUNT; i++ )
	{
		m_prevNetGestureActivity[i] = m_NetGestureActivity.Get( i );
		m_prevNetGestureStartTime[i] = m_NetGestureStartTime.Get( i );
	}

	BaseClass::OnPreDataChanged( updateType );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnDataChanged( DataUpdateType_t updateType )
{
	for ( int i = 0; i < GESTURE_SLOT_COUNT; i++ )
	{
		if ( ( m_NetGestureActivity[i] != m_prevNetGestureActivity[i] ) || ( m_NetGestureStartTime[i] != m_prevNetGestureStartTime[i] ) )
		{
			m_PlayerAnimState->HandleNetGesture( i, (Activity)m_NetGestureActivity[i] );
		}
	}

	// Check if the latch for noise level has changed and update our time
	if ( m_noiseLevelLatch != m_noiseLevelLatchOld )
	{
		m_noiseLevelLatchOld = m_noiseLevelLatch;
		m_noiseLevelTime = gpGlobals->curtime;
	}

	BaseClass::OnDataChanged( updateType );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateLayerOnDataChanged( int layerNum, int sequence, float startTime, int oldSequence, float oldStartTime )
{
	if ( sequence == oldSequence && startTime == oldStartTime )
	{
		return;
	}

	if ( startTime == oldStartTime )
	{
		// blending between standing/crouched/etc versions of the same anim, starting a new anim
		RestartLayerSequence( layerNum, sequence, 0.0f );
	}
	else
	{
		RestartLayerSequence( layerNum, sequence, startTime );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::RestartLayerSequence( int layerNum, int sequence, float startTime )
{
}


//--------------------------------------------------------------------------------------------------------
void RecvProxy_PlayerSequence( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_TerrorPlayer *pPlayer = (C_TerrorPlayer *)pStruct;

	if ( !pPlayer )
		return;

	// Validate the sequence (low violence, etc)
	int sequence = pPlayer->GetValidSequence( pData->m_Value.m_Int );

	// Store the sequence
	*(int *)pOut = sequence;

	pPlayer->SetReceivedSequence();

	// render bounds may have changed
	pPlayer->UpdateVisibility();
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_TerrorPlayer, DT_TerrorPlayer, CTerrorPlayer )

	RecvPropDataTable( "terrorlocaldata", 0, 0, &REFERENCE_RECV_TABLE(DT_TerrorLocalPlayerExclusive) ),

	RecvPropFloat( RECVINFO( m_mainSequenceStartTime ) ),
	RecvPropInt( RECVINFO( m_nSequence ), 0, RecvProxy_PlayerSequence ),

	RecvPropInt( RECVINFO( m_grenadeLayerSequence ) ),
	RecvPropInt( RECVINFO( m_fireLayerSequence ) ),
	RecvPropInt( RECVINFO( m_flinchLayerSequence ) ),
	RecvPropInt( RECVINFO( m_fidgetLayerSequence ) ),
	RecvPropInt( RECVINFO( m_reloadLayerSequence ) ),
	RecvPropInt( RECVINFO( m_reloadAltLayerSequence ) ),
	RecvPropInt( RECVINFO( m_reloadLayerNumShells ) ),

	RecvPropFloat( RECVINFO( m_grenadeLayerStartTime ) ),
	RecvPropFloat( RECVINFO( m_fireLayerStartTime ) ),
	RecvPropFloat( RECVINFO( m_flinchLayerStartTime ) ),
	RecvPropFloat( RECVINFO( m_fidgetLayerStartTime ) ),
	RecvPropFloat( RECVINFO( m_reloadLayerStartTime ) ),
	RecvPropFloat( RECVINFO( m_reloadAltLayerStartTime ) ),

	RecvPropEHandle( RECVINFO( m_hBuildableButtonUseEnt) ),

	RecvPropArray3( RECVINFO_ARRAY( m_NetGestureSequence ), RecvPropInt( RECVINFO( m_NetGestureSequence[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_NetGestureActivity ), RecvPropInt( RECVINFO( m_NetGestureActivity[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_NetGestureStartTime ), RecvPropFloat( RECVINFO( m_NetGestureStartTime[0] ) ) ),

	RecvPropFloat( RECVINFO( m_fServerAnimStartTime ) ),

	RecvPropBool( RECVINFO( m_hasVisibleThreats ) ),
	RecvPropFloat( RECVINFO( m_burnPercent ) ),
	RecvPropFloat( RECVINFO( m_bbqPercent ) ),
	RecvPropBool( RECVINFO( m_holdingObject ) ),
	RecvPropFloat( RECVINFO( m_healthBuffer ) ),
	RecvPropFloat( RECVINFO( m_healthBufferTime ) ),
	RecvPropBool( RECVINFO( m_isGoingToDie ) ),
	RecvPropFloat( RECVINFO( m_noiseLevel ) ),
	RecvPropInt( RECVINFO( m_noiseLevelLatch ) ),
	RecvPropInt( RECVINFO( m_iBloodyHandsLevel ) ),
	RecvPropDataTable( RECVINFO_DT( m_itTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropBool( RECVINFO( m_bAdrenalineActive ) ),
	RecvPropInt( RECVINFO( m_survivorCharacter ) ),
	RecvPropInt( RECVINFO( m_zombieClass ) ),
	RecvPropInt( RECVINFO( m_zombieState ), 0, RecvProxy_ZombieState ),
	RecvPropBool( RECVINFO( m_isIncapacitated ) ),
	RecvPropBool( RECVINFO( m_isCalm ) ),
	RecvPropEHandle( RECVINFO( m_useActionOwner ) ),
	RecvPropEHandle( RECVINFO( m_useActionTarget ) ),
	RecvPropInt( RECVINFO( m_iCurrentUseAction ) ),
	RecvPropEHandle( RECVINFO( m_reviveOwner ) ),
	RecvPropEHandle( RECVINFO( m_reviveTarget ) ),
	RecvPropEHandle( RECVINFO( m_tongueVictim ) ),
	RecvPropEHandle( RECVINFO( m_tongueOwner ) ),
	RecvPropDataTable( RECVINFO_DT( m_tongueVictimTimer ), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropVector( RECVINFO( m_initialTonguePullDir ) ),
	RecvPropBool( RECVINFO( m_isHangingFromTongue ) ),
	RecvPropBool( RECVINFO( m_reachedTongueOwner ) ),
	RecvPropBool( RECVINFO( m_isProneTongueDrag ) ),
	RecvPropEHandle( RECVINFO( m_positionEntity ) ),
	RecvPropEHandle( RECVINFO( m_customAbility ) ),
	RecvPropArray( RecvPropInt (RECVINFO( m_checkpointAwardCounts[0] ) ), m_checkpointAwardCounts ),
	RecvPropArray( RecvPropInt (RECVINFO( m_missionAwardCounts[0] ) ), m_missionAwardCounts ),
	RecvPropArray( RecvPropInt( RECVINFO( m_checkpointZombieKills[0] ) ), m_checkpointZombieKills ),
	RecvPropArray( RecvPropInt( RECVINFO( m_missionZombieKills[0] ) ), m_missionZombieKills ),
	RecvPropInt( RECVINFO( m_checkpointSurvivorDamage ) ),
	RecvPropInt( RECVINFO( m_missionSurvivorDamage ) ),
	RecvPropArray( RecvPropInt( RECVINFO(m_classSpawnCount[0] ) ), m_classSpawnCount ),
	RecvPropInt( RECVINFO( m_iMaxHealth ) ),

	RecvPropFloat( RECVINFO( m_maxDeadDuration ) ),
	RecvPropFloat( RECVINFO( m_totalDeadDuration ) ),

	RecvPropFloat( RECVINFO( m_jumpSupressedUntil ) ),

	RecvPropInt( RECVINFO( m_checkpointMedkitsUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointPillsUsed ) ),
	RecvPropInt( RECVINFO( m_missionMedkitsUsed ) ),
	RecvPropInt( RECVINFO( m_missionPillsUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointMolotovsUsed ) ),
	RecvPropInt( RECVINFO( m_missionMolotovsUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointPipebombsUsed ) ),
	RecvPropInt( RECVINFO( m_missionPipebombsUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointBoomerBilesUsed ) ),
	RecvPropInt( RECVINFO( m_missionBoomerBilesUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointAdrenalinesUsed ) ),
	RecvPropInt( RECVINFO( m_missionAdrenalinesUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointDefibrillatorsUsed ) ),
	RecvPropInt( RECVINFO( m_missionDefibrillatorsUsed ) ),
	RecvPropInt( RECVINFO( m_checkpointDamageTaken ) ),
	RecvPropInt( RECVINFO( m_missionDamageTaken ) ),
	RecvPropInt( RECVINFO( m_checkpointReviveOtherCount ) ),
	RecvPropInt( RECVINFO( m_missionReviveOtherCount ) ),
	RecvPropInt( RECVINFO( m_checkpointFirstAidShared ) ),
	RecvPropInt( RECVINFO( m_missionFirstAidShared ) ),
	RecvPropInt( RECVINFO( m_checkpointIncaps ) ),	
	RecvPropInt( RECVINFO( m_missionIncaps ) ),	
	RecvPropInt( RECVINFO( m_checkpointDamageToTank ) ),
	RecvPropInt( RECVINFO( m_checkpointDamageToWitch ) ),
	RecvPropInt( RECVINFO( m_missionAccuracy ) ),
	RecvPropInt( RECVINFO( m_checkpointHeadshots ) ),
	RecvPropInt( RECVINFO( m_checkpointHeadshotAccuracy ) ),
	RecvPropInt( RECVINFO( m_missionHeadshotAccuracy ) ),
	RecvPropInt( RECVINFO( m_checkpointDeaths ) ),
	RecvPropInt( RECVINFO( m_missionDeaths ) ),
	RecvPropInt( RECVINFO( m_checkpointMeleeKills ) ),
	RecvPropInt( RECVINFO( m_missionMeleeKills ) ),	

	RecvPropInt( RECVINFO( m_checkpointPZIncaps ) ),
	RecvPropInt( RECVINFO( m_checkpointPZTankDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZHunterDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZSmokerDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZBoomerDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZJockeyDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZSpitterDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZChargerDamage ) ),
	RecvPropInt( RECVINFO( m_checkpointPZKills ) ),
	RecvPropInt( RECVINFO( m_checkpointPZPounces ) ),
	RecvPropInt( RECVINFO( m_checkpointPZPushes ) ),
	RecvPropInt( RECVINFO( m_checkpointPZTankPunches ) ),
	RecvPropInt( RECVINFO( m_checkpointPZTankThrows ) ),
	RecvPropInt( RECVINFO( m_checkpointPZHung ) ),
	RecvPropInt( RECVINFO( m_checkpointPZPulled ) ),
	RecvPropInt( RECVINFO( m_checkpointPZBombed ) ),
	RecvPropInt( RECVINFO( m_checkpointPZVomited ) ),

	RecvPropInt( RECVINFO( m_checkpointPZHighestDmgPounce ) ),
	RecvPropInt( RECVINFO( m_checkpointPZLongestSmokerGrab ) ),
	RecvPropInt( RECVINFO( m_checkpointPZLongestJockeyRide ) ),
	RecvPropInt( RECVINFO( m_checkpointPZNumChargeVictims ) ),

	RecvPropBool( RECVINFO( m_isHangingFromLedge ) ),
	RecvPropBool( RECVINFO( m_isFallingFromLedge ) ),
	RecvPropDataTable( RECVINFO_DT( m_hangTimer ), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropVector( RECVINFO( m_hangAirPos ) ),
	RecvPropVector( RECVINFO( m_hangPos ) ),
	RecvPropVector( RECVINFO( m_hangStandPos ) ),
	RecvPropVector( RECVINFO( m_hangNormal ) ),
	RecvPropInt( RECVINFO( m_frustration ) ),
	RecvPropInt( RECVINFO( m_clientIntensity ) ),
	RecvPropEHandle( RECVINFO( m_pummelVictim ) ),
	RecvPropEHandle( RECVINFO( m_pummelAttacker ) ),
	RecvPropEHandle( RECVINFO( m_queuedPummelVictim ) ),

	RecvPropEHandle( RECVINFO( m_carryAttacker ) ),
	RecvPropEHandle( RECVINFO( m_carryVictim ) ),

	RecvPropEHandle( RECVINFO( m_pounceVictim ) ),
	RecvPropEHandle( RECVINFO( m_pounceAttacker ) ),
	RecvPropEHandle( RECVINFO( m_jockeyVictim ) ),
	RecvPropEHandle( RECVINFO( m_jockeyAttacker ) ),
	RecvPropVector( RECVINFO( m_jockeyDesiredMove ) ),
	RecvPropBool( RECVINFO( m_jockeyFirmAttach ) ),
	RecvPropBool( RECVINFO( m_jockeyRotatedDesire ) ),
		
	RecvPropInt( RECVINFO( m_knockdownReason ) ),
	RecvPropDataTable( RECVINFO_DT( m_knockdownTimer ), 0, &REFERENCE_RECV_TABLE(DT_IntervalTimer) ),
	RecvPropDataTable( RECVINFO_DT( m_staggerTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropVector( RECVINFO( m_staggerStart ) ),
	RecvPropVector( RECVINFO( m_staggerDir ) ),
	RecvPropFloat( RECVINFO( m_staggerDist ) ),
	RecvPropDataTable( RECVINFO_DT( m_tugTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropVector( RECVINFO( m_tugStart ) ),
	RecvPropVector( RECVINFO( m_tugDir ) ),
	RecvPropFloat( RECVINFO( m_tugDist ) ),
	RecvPropInt( RECVINFO( m_currentReviveCount ) ),
	RecvPropInt( RECVINFO( m_bIsOnThirdStrike ) ),
	RecvPropInt( RECVINFO( m_bIsFirstManOut ) ),
	RecvPropDataTable( RECVINFO_DT( m_music ), 0, &REFERENCE_RECV_TABLE(DT_Music) ),
	RecvPropBool( RECVINFO( m_usingMountedGun ) ),
	RecvPropBool( RECVINFO( m_usingMountedWeapon ) ),
	RecvPropBool( RECVINFO( m_isGhost ) ),
	RecvPropBool( RECVINFO( m_bWasPresentAtSurvivalStart ) ),

	RecvPropEHandle( RECVINFO( m_vocalizationSubject ) ),
	RecvPropDataTable( RECVINFO_DT( m_vocalizationSubjectTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),

	RecvPropVector( RECVINFO( m_pounceStartPosition ) ),
	RecvPropBool( RECVINFO( m_isAttemptingToPounce ) ),

	RecvPropFloat( RECVINFO( m_vomitStart ) ),
	RecvPropFloat( RECVINFO( m_vomitFadeStart ) ),

	RecvPropFloat( RECVINFO( m_bashedStart ) ),

	RecvPropFloat( RECVINFO( m_salivaStart ) ),

	RecvPropInt( RECVINFO( m_iVersusTeam ) ),
	RecvPropInt( RECVINFO( m_scrimmageType ) ),

	RecvPropEHandle( RECVINFO( m_lookatPlayer ) ),

	RecvPropBool( RECVINFO( m_bSurvivorGlowEnabled ) ),
	RecvPropBool( RECVINFO( m_bSurvivorPositionHidingWeapons ) ),
	
END_RECV_TABLE()

//--------------------------------------------------------------------------------------------------------
BEGIN_PREDICTION_DATA( C_TerrorPlayer )
	DEFINE_PRED_FIELD( m_customAbility, FIELD_EHANDLE, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_autoCrouchTimer.m_timestamp, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),

	DEFINE_PRED_FIELD( m_flNextShoveTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flLastShoveTime, FIELD_FLOAT, 0 ),
	DEFINE_PRED_FIELD( m_iShovePenalty, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()

//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer::C_TerrorPlayer() : m_music( this ), m_boneScaleList( 0, 4 ), m_bonePosScaleList( 0, 2 )
{
	AddVar( &m_Local.m_vecPunchAngle, &m_Local.m_iv_vecPunchAngle, LATCH_SIMULATION_VAR );
	AddVar( &m_Local.m_vecPunchAngleVel, &m_Local.m_iv_vecPunchAngleVel, LATCH_SIMULATION_VAR );

	// We need to do this here instead of in the C_CSPlayer constructor because the new animstate
	// will do a ToTerrorPlayer() on our this pointer, which would fail in the C_CSPlayer
	// constructor...
	m_PlayerAnimState = CreateTerrorPlayerAnimState( this );
	m_throwingGrenade = false;

	SetDefLessFunc( m_lowViolenceSequenceMap );

	m_teammateInFocus = INVALID_SURVIVOR_CHARACTER;
	m_focusOnTeammate = false;

	m_fLastScentUpdateTime = 0.0f;
	m_tongueVictimTimer.Invalidate();
	m_tongueOwner = NULL;
	m_tongueVictim = NULL;

	m_eyeVel = QAngle( 0, 0, 0 );
	m_eyeAccel = QAngle( 0, 0, 0 );
	m_eyePriorAngles = QAngle( 0, 0, 0 );
	m_eyeTimestamp = 0.0f;
	m_viewBobTotalTime = 0.0f;
	m_nBobUpdateFrame = 0;
	m_currentViewDistance = 0.0f;
	m_currentHealViewOffset.Init();
	m_currentHealViewYaw = 0.0f;
	m_savedHealAngles.Init();
	m_canResetHealAngles = false;
	m_hasSavedHealAngles = false;

	m_facialExpressionSceneName = NULL;
	m_facialExpressionScene = NULL;
	m_flFacialExpressionTime = 0.0f;

	m_previousVomitStart = 0.0f;

	for( int i=0; i<NUM_EXPRESSION_LEVELS; ++i )
	{
		m_angryFlexController[i] = (LocalFlexController_t)-1;	
		m_fearFlexController[i] = (LocalFlexController_t)-1;
	}
	m_deadFlexController = (LocalFlexController_t)-1;
	m_eyeUpDownFlexController = (LocalFlexController_t)-1;
	m_eyeRightLeftFlexController = (LocalFlexController_t)-1;
	m_eyeSaccadeTimer.Invalidate();
	m_eyeSaccadeYaw = 0.0f;
	m_eyeSaccadePitch = 0.0f;

	m_mouthFlexController = (LocalFlexController_t)-1;

	for ( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		m_Glow[ i ].m_glowAlpha = 0.0f;
		m_Glow[ i ].m_isAbilityTarget = false;
	}

	m_savedScrimmagePos = m_lineOfScrimmagePos;
	m_savedRearScrimmagePos = m_rearLineOfScrimmagePos;
	for ( int i=0; i<NUM_YARD_LINES; ++i )
	{
		m_savedYardLinePos[i] = m_yardLinePos[i];
	}

	m_pounceFlyLoop = NULL;

	m_pFlashlightBounceLight = NULL;
	m_iPoseParamDismount = 0;

	m_timeUseUpdate = 0;
	m_flElevatorTolerance = 0; // keep track of this for exiting elevators
	m_fStaredAtStartTime = 0;

	m_bWasAliveLastFrame = true;

	m_flLastStatsSaveTime = 0;

	m_jockeyFirmAttach = false;
	m_jockeyRotatedDesire = false;

	m_bWasPresentAtSurvivalStart = 0;

	m_bBandageParticlesPossiblyExist = false;

	m_noiseLevelTime = gpGlobals->curtime;
	m_noiseLevelLatchOld = m_noiseLevelLatch = 0;

	m_fScaleFactor = 1.0f;
	m_nBoneScaleListInitializedToModel = -1;

	m_fJockeyAttachTime = 0.0f;

	m_bForceNoPrediction = false;
	m_hBuildableButtonUseEnt = nullptr;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer::~C_TerrorPlayer()
{
	RemoveTerrorTeammateFlashlight( entindex() );
	// Make sure stats are saved even when player disconnects
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(i);
		if ( !localPlayer )
			continue;
		if ( localPlayer == this )
		{
			SavePerformanceStats( PLAYER_STATS_REASON_DESTROY, SCENARIO_RESTART );
			break;
		}
	}

	for ( int i = 0 ; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		RemoveLaserSightEffect( i );
	}

	ParticleProp()->StopParticlesNamed( "blood_bleedout", true );
	ParticleProp()->StopParticlesNamed( "blood_incapacitated", true );

	for ( int i=0; i<NUM_YARD_LINES; ++i )
	{
		m_yardLinePanelWrapper[i].Deactivate();
	}

	StopPounceFlyLoop();

	RemoveFlashlightBounceLight();

	UpdateSpeechVOIP( false );
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer* C_TerrorPlayer::GetLocalTerrorPlayer( int nSlot /*= -1*/ )
{
	return (C_TerrorPlayer*)C_BasePlayer::GetLocalPlayer( nSlot );
}

void C_TerrorPlayer::ResetPerformanceStats()
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(i);
		if ( !localPlayer )
			continue;

		DevMsg( "[STATS] ResetPerformanceStats for player '%s'\n", localPlayer->GetPlayerName() );
		localPlayer->m_flLastStatsSaveTime = 0;
	}
}

void C_TerrorPlayer::SavePerformanceStats( PlayerStatsReason_t iReason, ScenarioRestartReason eScenarioRestartReason )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer(i);
		if ( !localPlayer )
			continue;

		localPlayer->m_flLastStatsSaveTime = Plat_FloatTime();

		//
		// Prepare statistics
		//
		bool bIsVersusChapterEnd = CTerrorGameRules::IsVersusMode() && TerrorGameRules() && TerrorGameRules()->InSecondHalfOfRound() &&
			( iReason == PLAYER_STATS_REASON_ROUNDEND ) && ( eScenarioRestartReason == SCENARIO_VERSUS_FLIP );
		bool bVsWin = false;
		if ( bIsVersusChapterEnd )
		{
			int iVersusTeam = localPlayer->GetVersusTeam(), iOtherTeam = 1 + !( iVersusTeam - 1 );
			
			int iMyScore = TerrorGameRules()->GetChapterScore( iVersusTeam );
			if ( !iMyScore )
				iMyScore = TerrorGameRules()->GetTeamScore( iVersusTeam, false );
			
			int iOtherScore = TerrorGameRules()->GetChapterScore( iOtherTeam );
			if ( !iOtherScore )
				iOtherScore = TerrorGameRules()->GetTeamScore( iOtherTeam, false );

			bVsWin = (iMyScore >= iOtherScore);
		}

		//
		// Write into player profile
		//
		int iCtrlr = i;
#ifdef _X360
		iCtrlr = XBX_GetUserId( i );
#endif
		if ( IPlayerLocal *pMmPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr ) )
		{
			TitleData1 td1 = * ( TitleData1 const * ) pMmPlayer->GetPlayerTitleData( 0 );
#define TD1UPDATE( fieldname, fieldname_string ) pMmPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), fieldname_string ), &td1.fieldname, sizeof( td1.fieldname ) )
			if ( bIsVersusChapterEnd )
			{
				// total games played
				++ td1.vsRoundsPlayed;
				TD1UPDATE( vsRoundsPlayed, "TD1.VS.COUNT" );

				// total wins counter
				if ( bVsWin )
				{
					++ td1.vsRoundsWon;
					TD1UPDATE( vsRoundsWon, "TD1.VS.WINS" );
				}

				// last games streak
				td1.vsRoundsStreak01 <<= 1ull;
				td1.vsRoundsStreak01 |= ( bVsWin ? 1ull : 0ull );
				TD1UPDATE( vsRoundsStreak01, "TD1.VS.STREAK01" );

#if 0
				DevMsg( "sk_versus UPDATE [%s]: wins = %d/%d, streak = %llx\n",
					pMmPlayer->GetName(), td1.vsRoundsWon, td1.vsRoundsPlayed, td1.vsRoundsStreak01 );
#endif
			}
#undef TD1UPDATE
		}
	}
}

C_TerrorPlayer *C_TerrorPlayer::GetLocalPlayerSpectatingTargetOrTargetIfNone( C_TerrorPlayer *pTarget )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		C_TerrorPlayer *pLocalPlayer = GetLocalTerrorPlayer( hh );
		if ( pLocalPlayer && 
			( pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE || pLocalPlayer->GetObserverMode() == OBS_MODE_CHASE ) )
		{
			C_TerrorPlayer *target = ToTerrorPlayer( pLocalPlayer->GetObserverTarget() );
			if ( target == pTarget )
			{
				return pLocalPlayer;
			}
		}
	}

	return pTarget;
}

//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer* C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer( int nSlot /*= -1*/ )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer( nSlot );

	if ( player && player->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		C_BaseEntity *target = player->GetObserverTarget();

		if ( target && target->IsPlayer() )
		{
			return ToTerrorPlayer( target );
		}
	}
	return player;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return the local player, or the player being spectated in-eye or thirdperson
 */
C_TerrorPlayer* C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer( int nSlot /*= -1*/ )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer( nSlot );

	if ( player && ( player->GetObserverMode() == OBS_MODE_IN_EYE || player->GetObserverMode() == OBS_MODE_CHASE ) )
	{
		C_BaseEntity *target = player->GetObserverTarget();

		if ( target && target->IsPlayer() )
		{
			return ToTerrorPlayer( target );
		}
	}
	return player;
}

bool C_TerrorPlayer::IsLocalTerrorPlayer( const C_TerrorPlayer *pPlayer )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		if ( GetLocalTerrorPlayer( hh ) == pPlayer )
			return true;
	}
	return false;
}

bool C_TerrorPlayer::IsLocalOrInEyeTerrorPlayer( const C_TerrorPlayer *pPlayer )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		if ( GetLocalOrInEyeTerrorPlayer( hh ) == pPlayer )
			return true;
	}
	return false;
}

bool C_TerrorPlayer::IsLocalOrSpectatedTerrorPlayer( const C_TerrorPlayer *pPlayer )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		if ( GetLocalOrSpectatedTerrorPlayer( hh ) == pPlayer )
			return true;
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::CanShowClassMenu( void ) const
{
	return m_iTeamNum == TEAM_ZOMBIE || m_iTeamNum == TEAM_SURVIVOR;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayer::GetUseTarget( void )
{
	return m_useEntIndex;
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayer::GetPotentialUseTarget( void )
{
	return m_potentialUseEntIndex;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnWeaponFired( void )
{
	if ( !m_continuousFiringTimer.HasStarted() )
	{
		m_continuousFiringTimer.Start();
	}

	m_lastFiredWeaponTimer.Start();	
}


//--------------------------------------------------------------------------------------------------------
extern ConVar r_flashlightmuzzleflash;
void C_TerrorPlayer::ProcessMuzzleFlashEvent( void )
{
	CTerrorGun *gun = ToTerrorGun( GetActiveWeapon() );
	if ( !gun )
		return;

	if ( !IsLocalPlayer( this ) )
	{
		gun->AddFireBulletSpread();
		if ( r_flashlightmuzzleflash.GetBool() ) TriggerTerrorTeammateMuzzleFlash( entindex() );
	}

	// Whether we are first or third, we will track flashes to determine when we want post-flash smoke.
	// When the time comes to actually smoke, we'll think about first-n-thirdness to determine where to smoke at.
	gun->OnMuzzleFlash();

	BaseClass::ProcessMuzzleFlashEvent();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::ClientThink( void )
{
	BaseClass::ClientThink();

	if ( !m_bWasAliveLastFrame && IsAlive() )
	{
		// We respawned or got rescued or similar. Clean our ragdoll state, so that flashlight keeps working. (I know, it's insane.)
		ClearRagdoll();
	}
	m_bWasAliveLastFrame = IsAlive();


	if ( !IsBot() )
	{
		if ( m_timeUseUpdate < gpGlobals->curtime )
		{
			UpdateUseTarget();
			m_timeUseUpdate = gpGlobals->curtime + cl_use_update_interval.GetFloat();
		}
	}

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		UpdateGlow();
	}

	if ( IsAlive() )
	{
		if ( !IsLocalPlayer( this ) )
		{
			// NOTE: Not all weapons are terror guns, hunter claw for example
			CTerrorGun *gun = ToTerrorGun( GetActiveWeapon() );
			if ( gun )
			{
				gun->UpdateSpread();
			}
		}
	}

	if ( GetPounceAttacker() != NULL )
	{
		m_knockdownTimer.Start();
	}
	
	// if we havent fired our weapon in a while, we're no longer "continuously firing"
	const float angryFireTime = 5.0f;
	if ( GetTimeSinceLastFiredWeapon() > angryFireTime )
	{
		m_continuousFiringTimer.Invalidate();
	}
}


//--------------------------------------------------------------------------------------------------------
#define CIGARETTE_PARTICLE_EFFECT_NAME "cigarette_smoke"
#define LINE_OF_SCRIMMAGE_PARTICLE_EFFECT_NAME "molotov_groundfire"
#define SPORE_TRAIL_PARTICLE_EFFECT_NAME "smoker_spore_trail"
#define SPIT_TRAIL_PARTICLE_EFFECT_NAME "spitter_slime_trail"
#define IT_VOMIT_PARTICLE_EFFECT_NAME "boomer_vomit_survivor"
#define IT_VOMIT_PARTICLE_EFFECT_NAME_INFECTED "boomer_vomit_infected"
#define IT_SCREEN_VOMIT_PARTICLE_EFFECT_NAME "boomer_vomit_screeneffect"
#define SMOKER_ATTACK_PARTICLE_EFFECT_NAME "smoker_spore_attack"
#define SMOKER_TONGUE_WRAP_PARTICLE_EFFECT_NAME "tongue_wrap"
#define SCREEN_FIRE_PARTICLE_EFFECT_NAME "burning_character_screen"
#define SCREEN_ADRENALINE_PARTICLE_EFFECT_NAME "screen_adrenaline"
#define SPEECH_VIOP_PARTICLE_EFFECT_NAME "speech_voice"


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	BaseClass::OnNewParticleEffect( pszParticleName, pNewParticleEffect );

	if ( FStrEq( pszParticleName, CIGARETTE_PARTICLE_EFFECT_NAME ) )
	{
		m_cigaretteParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, LINE_OF_SCRIMMAGE_PARTICLE_EFFECT_NAME ) )
	{
		m_lineOfScrimmageParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, SCREEN_ADRENALINE_PARTICLE_EFFECT_NAME ) )
	{
		m_screenAdrenalineParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, SCREEN_FIRE_PARTICLE_EFFECT_NAME ) )
	{
		m_screenFireParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, SPEECH_VIOP_PARTICLE_EFFECT_NAME ) )
	{
		m_speechVOIPParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, "bandage_01" ) )
	{
		m_bBandageParticlesPossiblyExist = true;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	BaseClass::OnParticleEffectDeleted( pParticleEffect );

	// i don't know that these are needed because of cutlreference, but playing it safe
	if ( m_cigaretteParticleEffect() == pParticleEffect )
	{
		m_cigaretteParticleEffect = NULL;
	}
	else if ( m_lineOfScrimmageParticleEffect() == pParticleEffect )
	{
		m_lineOfScrimmageParticleEffect = NULL;
	}
	else if ( m_sporeTrailParticleEffect() == pParticleEffect )
	{
		m_sporeTrailParticleEffect = NULL;
	}
	else if ( m_ITVomitEffect() == pParticleEffect )
	{
		m_ITVomitEffect = NULL;
	}
	else if ( m_ITVomitScreenEffect() == pParticleEffect )
	{
		m_ITVomitScreenEffect = NULL;
	}
	else if ( m_smokeAttackEffect() == pParticleEffect )
	{
		m_smokeAttackEffect = NULL;
	}
	else if ( m_screenFireParticleEffect() == pParticleEffect )
	{
		m_screenFireParticleEffect = NULL;
	}
	else if ( m_screenAdrenalineParticleEffect() == pParticleEffect )
	{
		m_screenAdrenalineParticleEffect = NULL;
	}
	else if ( m_speechVOIPParticleEffect() == pParticleEffect )
	{
		m_speechVOIPParticleEffect = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
char const * C_TerrorPlayer::DamageDecal( int bitsDamageType, int gameMaterial )
{
	if ( GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return "";

	if ( UTIL_IsLowViolence() )
		return "";

	return BaseClass::DamageDecal( bitsDamageType, gameMaterial );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnRagdollCreated( C_ClientRagdoll *pRagdoll )
{
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsAbleToHaveFireEffect( void ) const
{
	// Survivors never catch on fire
	if ( IsOnASurvivorTeam() )
		return false;

	// Tanks always burn, even in Germany (for gameplay)
	if ( IsA( ZOMBIE_TANK ) )
		return true;

	return !UTIL_IsLowViolence();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateParticles( void )
{
	BaseClass::UpdateParticles();
	UpdateCigaretteSmoke();
	UpdateLineOfScrimmage();
	UpdateSporeTrail();
	UpdateSpitTrail();
	UpdateITVomit();
	UpdateSmokerSmokeAttack();
	UpdateSmokerSaliva();
	UpdateBashedEffect();
	UpdateScreenFire();
	UpdateScreenAdrenaline();
	UpdateBandages();
	UpdateSpeechVOIP();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateScreenFire( void )
{
	if ( IsLocalOrInEyeTerrorPlayer( this ) && GetEffectEntity() != NULL )
	{
		if ( !m_screenFireParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DispatchParticleEffect( SCREEN_FIRE_PARTICLE_EFFECT_NAME, PATTACH_CUSTOMORIGIN, this, -1, false, GetSplitScreenPlayerSlot() );
		}
	}
	else
	{
		if ( m_screenFireParticleEffect.IsValid() )
		{
			m_screenFireParticleEffect->StopEmission();
			m_screenFireParticleEffect = NULL;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateScreenAdrenaline( void )
{
	if ( IsLocalOrInEyeTerrorPlayer( this ) && IsAdrenalineActive() )
	{
		if ( !m_screenAdrenalineParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DispatchParticleEffect( SCREEN_ADRENALINE_PARTICLE_EFFECT_NAME, PATTACH_CUSTOMORIGIN, this, -1, false, GetSplitScreenPlayerSlot() );
		}
	}
	else
	{
		if ( m_screenAdrenalineParticleEffect.IsValid() )
		{
			m_screenAdrenalineParticleEffect->StopEmission();
			m_screenAdrenalineParticleEffect = NULL;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateCigaretteSmoke( void )
{
	// No survivors smoke in L4D2.  If we add the L4D1 guys back in at some point
	// we should re-enable this.
#if 0
	bool wantsSmoke = IsAlive() &&
		GetTeamNumber() == TEAM_SURVIVOR &&
		GetCharacter() == SURVIVOR_NAMVET &&
		GetLocalOrInEyeTerrorPlayer() != this &&
		GetRenderAlpha() == 255;

	if ( wantsSmoke )
	{
		if ( !m_cigaretteParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DispatchParticleEffect( CIGARETTE_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, "cigarette" );
		}
	}
	else
	{
		if ( m_cigaretteParticleEffect.IsValid() )
		{
			m_cigaretteParticleEffect->StopEmission();
			m_cigaretteParticleEffect->SetRemoveFlag();
			m_cigaretteParticleEffect = NULL;
		}
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSporeTrail( void )
{
	bool wantsSporeTrail = IsAlive() && IsA( ZOMBIE_SMOKER ) && !IsGhost();

	if ( wantsSporeTrail )
	{
		if ( !m_sporeTrailParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			m_sporeTrailParticleEffect = ParticleProp()->Create( SPORE_TRAIL_PARTICLE_EFFECT_NAME, PATTACH_ABSORIGIN_FOLLOW );
			if ( m_sporeTrailParticleEffect.IsValid() )
			{
				ParticleProp()->AddControlPoint( m_sporeTrailParticleEffect, 1, this, PATTACH_ABSORIGIN_FOLLOW );
				m_sporeTrailParticleEffect->SetControlPoint( 0, GetAbsOrigin() );
				m_sporeTrailParticleEffect->SetControlPoint( 1, GetAbsOrigin() );
				m_sporeTrailParticleEffect->SetControlPointEntity( 0, this );
				m_sporeTrailParticleEffect->SetControlPointEntity( 1, this );
			}
		}
		else
		{
			m_sporeTrailParticleEffect->SetNeedsBBoxUpdate( true );
			m_sporeTrailParticleEffect->SetSortOrigin( GetAbsOrigin() );
		}
	}
	else
	{
		if ( m_sporeTrailParticleEffect.IsValid() )
		{
			m_sporeTrailParticleEffect->StopEmission();
			m_sporeTrailParticleEffect->SetRemoveFlag();
			m_sporeTrailParticleEffect = NULL;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSpitTrail( void )
{
	bool wantsSpitTrail = IsAlive() && 
			IsA( ZOMBIE_SPITTER ) && 
			!IsGhost() &&
			GetLocalOrInEyeTerrorPlayer() != this &&
			GetRenderAlpha() == 255;;

	if ( wantsSpitTrail )
	{
		if ( !m_SpitTrailParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();

			m_SpitTrailParticleEffect = ParticleProp()->Create( SPIT_TRAIL_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, "mouth" );
			m_SpitTrailParticleEffect->SetControlPointEntity( 0, this );
		}
	}
	else
	{
		if ( m_SpitTrailParticleEffect.IsValid() )
		{
			m_SpitTrailParticleEffect->StopEmission( false, true, true );
			m_SpitTrailParticleEffect->SetRemoveFlag();
			m_SpitTrailParticleEffect = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateITVomit( void )
{
	bool wantsITVomit = IsAlive() && 
		!m_itTimer.IsElapsed() &&
		( m_itTimer.GetElapsedTime() < 17.0f );

	if ( wantsITVomit )
	{
		if ( !m_ITVomitEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();

			m_ITVomitEffect = ParticleProp()->Create( IsOnASurvivorTeam() ? IT_VOMIT_PARTICLE_EFFECT_NAME : IT_VOMIT_PARTICLE_EFFECT_NAME_INFECTED, PATTACH_ABSORIGIN_FOLLOW );
			if ( m_ITVomitEffect.IsValid() )
			{
				ParticleProp()->AddControlPoint( m_ITVomitEffect, 1, this, PATTACH_ABSORIGIN_FOLLOW );
				m_ITVomitEffect->SetControlPoint( 0, GetAbsOrigin() );
				m_ITVomitEffect->SetControlPoint( 1, GetAbsOrigin() );
				m_ITVomitEffect->SetControlPointEntity( 0, this );
				m_ITVomitEffect->SetControlPointEntity( 1, this );
			}
		}
		else
		{
			m_ITVomitEffect->SetNeedsBBoxUpdate( true );
			m_ITVomitEffect->SetSortOrigin( GetAbsOrigin() );
		}
	}
	else
	{
		if ( m_ITVomitEffect.IsValid() )
		{
			m_ITVomitEffect->StopEmission();
			m_ITVomitEffect = NULL;
		}
	}

	if ( m_vomitStart > m_previousVomitStart )
	{
		// Check if this player is being rendered through one of the split screen views
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( nSlot )
		{
			if ( ( GetLocalOrInEyeTerrorPlayer( nSlot ) == this ) && !m_ITVomitScreenEffect.IsValid() )
			{
				MDLCACHE_CRITICAL_SECTION();
				m_ITVomitScreenEffect = ParticleProp()->Create( IT_SCREEN_VOMIT_PARTICLE_EFFECT_NAME, PATTACH_CUSTOMORIGIN );
				if ( m_ITVomitScreenEffect.IsValid() )
				{
					// slam this value to make sure the particle system isn't drawn automagically with the viewmodel
					m_ITVomitScreenEffect->m_pDef->SetDrawThroughLeafSystem( false );
	
					ParticleProp()->AddControlPoint( m_ITVomitScreenEffect, 1, this, PATTACH_CUSTOMORIGIN );
					m_ITVomitScreenEffect->SetControlPoint( 0, GetAbsOrigin() );
					m_ITVomitScreenEffect->SetControlPoint( 1, GetAbsOrigin() );
					m_ITVomitScreenEffect->SetControlPointEntity( 0, this );
					m_ITVomitScreenEffect->SetControlPointEntity( 1, this );
				}

				// Only do this once
				break;
			}
		}
	}
	else if ( (!wantsITVomit || GetViewEntity() != NULL) && m_ITVomitScreenEffect.IsValid() )
	{
		m_ITVomitScreenEffect->StopEmission();
		m_ITVomitScreenEffect = NULL;
	}

	m_previousVomitStart = m_vomitStart;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateBandages( void )
{
	if ( m_bBandageParticlesPossiblyExist && IsLocalOrInEyeTerrorPlayer( this ) )
	{
		if ( !( IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) || IsPerformingActionOnSelf( USE_ACTION_HEALING ) ) )
		{
			ParticleProp()->StopParticlesNamed( "bandage_01", true, GetSplitScreenPlayerSlot() );
			m_bBandageParticlesPossiblyExist = false;
		}
	}
}

extern ConVar sv_disable_glow_survivors;
//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::ShouldShowVOIPIcon() const
{
	// Hide all Voice icons in Realism mode, so they can't be used to highlight players
	if ( sv_disable_glow_survivors.GetBool() )
		return false;

	return ( GetClientVoiceMgr()->IsPlayerSpeaking( entindex() ) && !IsLocalPlayer( this ) );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSpeechVOIP( void )
{
	UpdateSpeechVOIP( ShouldShowVOIPIcon() );

	if ( !IsAlive() || GetTeamNumber() == TEAM_SPECTATOR || IsDormant() )
	{
		if ( m_speechVOIPParticleEffect.IsValid() )
		{
			m_speechVOIPParticleEffect->StopEmission();
			ParticleProp()->StopParticlesNamed( SPEECH_VIOP_PARTICLE_EFFECT_NAME, true );
			m_speechVOIPParticleEffect = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::AreScreenSpaceVomitParticlesActive( void ) const
{
	if ( !m_ITVomitScreenEffect.IsValid() )
	{
		return false;
	}
	if ( !m_ITVomitScreenEffect->IsValid() )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::DrawScreenSpaceVomitParticles( void )
{
	if ( !m_ITVomitScreenEffect.IsValid() )
	{
		return;
	}
	if ( !m_ITVomitScreenEffect->IsValid() )
	{
		return;
	}

	RenderableInstance_t instance;
	instance.m_nAlpha = 255;
	m_ITVomitScreenEffect->DrawModel( 1, instance );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSmokerSmokeAttack( void )
{
	bool wantsSmokeAttack = IsAlive() && 
		IsOnASurvivorTeam() && 
		IsTongueVictim() &&
		ReachedTongueOwner();

	if ( wantsSmokeAttack )
	{
		if ( !m_smokeAttackEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			m_smokeAttackEffect = ParticleProp()->Create( SMOKER_ATTACK_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, "mouth" );
			if ( m_smokeAttackEffect.IsValid() )
			{
				ParticleProp()->AddControlPoint( m_smokeAttackEffect, 1, GetTongueOwner(), PATTACH_POINT_FOLLOW, "smoker_mouth" );
			}
		}
	}
	else
	{
		if ( m_smokeAttackEffect.IsValid() )
		{
			m_smokeAttackEffect->StopEmission();
			m_smokeAttackEffect = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSmokerSaliva( void )
{
	if ( IsAlive() && IsOnASurvivorTeam() && m_salivaStart )
	{
		if ( IsLocalOrInEyeTerrorPlayer( this ) )
		{
			DispatchParticleEffect( "smoker_screen_effect", PATTACH_CUSTOMORIGIN, this, -1, false, GetSplitScreenPlayerSlot() );
		}
	}
	m_salivaStart = 0.f;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateBashedEffect( void )
{
	if ( IsAlive() && GetTeamNumber() == TEAM_ZOMBIE && m_bashedStart )
	{
		if ( IsLocalPlayer( this ) )
		{
			DispatchParticleEffect( "screen_bashed", PATTACH_CUSTOMORIGIN, this, -1, false, GetSplitScreenPlayerSlot() );
		}
	}
	m_bashedStart = 0.f;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::CastsFlashlightShadows( void ) const
{
	return GetTeamNumber() != TEAM_ZOMBIE || ZombieInfectedFlashlightShadows.GetBool();
}


//--------------------------------------------------------------------------------------------------------
const char *C_TerrorPlayer::GetFlashlightTextureName( void ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ZombieInfectedFlashlightTexture.GetString();
	}

	return NULL; // choose the default flashlight texture
}


//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetFlashlightFOV( void ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ZombieInfectedFlashlightFOV.GetFloat();
	}

	return 0.0f; // choose the default flashlight FOV
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetFlashlightFarZ( void ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ZombieInfectedFlashlightFarZ.GetFloat();
	}

	return 0.0f; // choose the default far Z
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetFlashlightLinearAtten( void ) const
{
	if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		return ZombieInfectedFlashlightLinearAtten.GetFloat();
	}

	return 0.0f; // choose the default flashlight attenuation
}

extern void FormatViewModelAttachment( C_BasePlayer *pPlayer, Vector &vOrigin, bool bInverse );

//--------------------------------------------------------------------------------------------------------
//
// Low perf tracking
//

// Server convars
ConVar SurvivorBotPerfCrawl( "sb_perf_crawl", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "If true, survivor bot will be doing a perf-crawl walk through the map" );
ConVar SurvivorBotPerfDump( "sb_perf_dump", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "If true, low perf places will be dumped" );
ConVar SurvivorBotPerfDumpBots( "sb_perf_dump_bots", "", FCVAR_REPLICATED | FCVAR_CHEAT, "Which bots to use for dumping: namvet, girl, biker, manager" );

// Client convars
#ifdef IS_WINDOWS_PC
ConVar SurvivorBotPerfCollect( "sb_perf_collect", "1", FCVAR_DEVELOPMENTONLY, "Collect perf for Steam stats" );
#else
ConVar SurvivorBotPerfCollect( "sb_perf_collect", "0", FCVAR_DEVELOPMENTONLY, "Collect perf for Steam stats" );
#endif
ConVar SurvivorBotPerfLow( "sb_perf_dump_low", "40", FCVAR_DEVELOPMENTONLY, "Low perf threshold" );
ConVar SurvivorBotPerfLowDist( "sb_perf_dump_low_dist", "64", FCVAR_DEVELOPMENTONLY, "Dump low perf points at least this distance apart" );

static float  s_PerfCrawlLow_realtime = 0.0f;
static Vector s_PerfCrawlLow_pos = Vector( 0, 0, 0 );
static int    s_PerfCrawlLow_fpsValue = 100;
static const int s_PerfCrawlLow_fpsCount = 10;	// how many frames to keep for fps smoothing
static float  s_PerfCrawlLow_fps[ s_PerfCrawlLow_fpsCount ];

struct PerfCrawlLowData_t
{
	float m_fGameTime;
	Vector m_pos;
	QAngle m_ang;
	int m_nFps;
	bool m_bOverwritten;
};

static CUtlVector< PerfCrawlLowData_t > s_PerfCrawlLow_Records( 100, 0 );

class C_PerfCrawlListener : public CGameEventListener
{
public:
	virtual bool Init()
	{
		ListenForGameEvent( "game_newmap" );
		return true;
	}
	virtual void FireGameEvent( IGameEvent *event )
	{
		char const *szName = event->GetName();
		if ( !Q_strcmp( szName, "game_newmap" ) )
		{
			s_PerfCrawlLow_Records.RemoveAll();
		}
	}
} g_c_PerfCrawlListener;

void PerfCrawlLow_Report( KeyValues *pKV )
{
	for ( int k = 0; k < s_PerfCrawlLow_Records.Count(); ++ k )
	{
		PerfCrawlLowData_t const &x = s_PerfCrawlLow_Records[ k ];

		KeyValues *pRec = new KeyValues( "fpsinmap" );

		pRec->SetInt( "X", x.m_pos.x );
		pRec->SetInt( "Y", x.m_pos.y );
		pRec->SetInt( "Z", x.m_pos.z );

		pRec->SetFloat( "fps", x.m_nFps );

		pKV->AddSubKey( pRec );
	}

	s_PerfCrawlLow_Records.RemoveAll();
	
	DevWarning( "Low Perf Report: reported successfully.\n" );
}

static void PerfCrawlLow_RememberForReport( PerfCrawlLowData_t const &x )
{
	if ( s_PerfCrawlLow_Records.Count() < 1024 )
	{
		if ( ( x.m_pos - s_PerfCrawlLow_pos ).IsLengthGreaterThan( SurvivorBotPerfLowDist.GetFloat() ) ||
			   x.m_nFps < s_PerfCrawlLow_fpsValue )
		{
			s_PerfCrawlLow_pos = x.m_pos;
			s_PerfCrawlLow_fpsValue = x.m_nFps;

			if ( s_PerfCrawlLow_Records.Count() &&
				 !s_PerfCrawlLow_Records[ s_PerfCrawlLow_Records.Count() - 1 ].m_bOverwritten &&
				 ( x.m_pos - s_PerfCrawlLow_Records[ s_PerfCrawlLow_Records.Count() - 1 ].m_pos ).IsLengthLessThan( SurvivorBotPerfLowDist.GetFloat() ) )
			{
				s_PerfCrawlLow_Records[ s_PerfCrawlLow_Records.Count() - 1 ] = x;
				s_PerfCrawlLow_Records[ s_PerfCrawlLow_Records.Count() - 1 ].m_bOverwritten = true;
			}
			else
			{
				s_PerfCrawlLow_Records.AddToTail( x );
			}
			
			DevWarning( "Low Perf Report: %d fps: map %s; setpos %f %f %f; setang %f %f %f; (#%d)\n", x.m_nFps, engine->GetLevelName(), x.m_pos.x, x.m_pos.y, x.m_pos.z, x.m_ang.x, x.m_ang.y, x.m_ang.z, s_PerfCrawlLow_Records.Count() );
		}
	}
	else
	{
		DevWarning( "Low Perf Report: %d fps: map %s; setpos %f %f %f; setang %f %f %f; (not remembered)\n", x.m_nFps, engine->GetLevelName(), x.m_pos.x, x.m_pos.y, x.m_pos.z, x.m_ang.x, x.m_ang.y, x.m_ang.z );
	}
}

static void PerfCrawlLow_Reset()
{
	s_PerfCrawlLow_pos = Vector( 0, 0, 0 );
	memset( s_PerfCrawlLow_fps, 0, sizeof( s_PerfCrawlLow_fps ) );
	s_PerfCrawlLow_realtime = gpGlobals->realtime;
}

static void PerfCrawlLow_Logged()
{
	memset( s_PerfCrawlLow_fps, 0, sizeof( s_PerfCrawlLow_fps ) );
}


static int PerfCrawlLow_FpsSmooth()
{
	float flFrameTime = gpGlobals->realtime - s_PerfCrawlLow_realtime;
	s_PerfCrawlLow_realtime = gpGlobals->realtime;

	if ( flFrameTime > 0.0f && flFrameTime < 1.0f )
	{
		// Valid case
	}
	else if ( flFrameTime != 0.0f )
	{
		PerfCrawlLow_Reset();
		return 0;
	}
	else
	{
		return 0;
	}

	float flFps = ( 1.0f / flFrameTime );

	if ( s_PerfCrawlLow_fpsCount <= 1 )
	{
		return flFps;
	}

	float flFpsSum = flFps;
	int numFps = 1;
	bool bNeedMoreData = false;

	for ( int k = 0; k < s_PerfCrawlLow_fpsCount - 1; ++ k )
	{
		s_PerfCrawlLow_fps[ k ] = s_PerfCrawlLow_fps[ k + 1 ];
		if ( s_PerfCrawlLow_fps[ k + 1 ] > 0.0f )
		{
			flFpsSum += s_PerfCrawlLow_fps[ k + 1 ];
			++ numFps;
		}
		else
		{
			bNeedMoreData = true;
		}
	}

	s_PerfCrawlLow_fps[ s_PerfCrawlLow_fpsCount - 1 ] = flFps;

	return bNeedMoreData ? 0 : (flFpsSum / numFps);
}

static bool IsRunningSteamBeta()
{
#ifdef IS_WINDOWS_PC
	static bool s_bRunningSteamBeta =
		SteamUtils() ?
			( k_EUniverseBeta == SteamUtils()->GetConnectedUniverse() ) :
			false;

	return s_bRunningSteamBeta;
#else
	return false;
#endif
}

static bool IsAllowedPerfCollection()
{
	static bool s_bAllowPerfCollection = IsRunningSteamBeta() && !Sys_RunningWithDebugModules();
	return s_bAllowPerfCollection;
}

//
// End of low perf tracking
//
//--------------------------------------------------------------------------------------------------------



//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::Simulate( void )
{
#ifdef IS_WINDOWS_PC
	if ( IsAllowedPerfCollection() )
#endif
	{
		// Perf collection for Steam stats
		if ( SurvivorBotPerfCollect.GetBool() )
		{
			int nFps = PerfCrawlLow_FpsSmooth();

			if ( nFps > 0 &&
				nFps < SurvivorBotPerfLow.GetInt() )
			{
				C_BasePlayer *pPlayer = NULL;

				FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSsPlayer )
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( iSsPlayer );
					pPlayer = C_BasePlayer::GetLocalOrSpectatedPlayer();
					if ( !pPlayer )
						continue;
					else
						break;
				}

				if ( pPlayer )
					// Using player0 as perf collection source
				{
					Vector pos = pPlayer->GetAbsOrigin();
					QAngle ang = pPlayer->GetAbsAngles();

					PerfCrawlLowData_t data = {0};
					data.m_fGameTime = gpGlobals->curtime;
					data.m_pos = pos;
					data.m_ang = ang;
					data.m_nFps = nFps;

					PerfCrawlLow_RememberForReport( data );

					PerfCrawlLow_Logged();
				}
			}
		}
		// Track low perf when requested
		else if ( SurvivorBotPerfDump.GetBool() && ( IsAlive() && IsOnASurvivorTeam() ) )
		{
			bool bSignalPerfDump = true;
			char const *szBotName = SurvivorBotPerfDumpBots.GetString();
			unsigned int iCharacter = GetCharacter();
			if ( szBotName && *szBotName )
			{
				bSignalPerfDump = false;
				if ( iCharacter < INVALID_SURVIVOR_CHARACTER &&
					strlen( szBotName ) > iCharacter )
				{
					char ch = szBotName[ iCharacter ];
					char const *szUse = "+1Xx";
					if ( strchr( szUse, ch ) )
						bSignalPerfDump = true;
				}
			}

			if ( bSignalPerfDump )
			{
				int nFps = PerfCrawlLow_FpsSmooth();
				if ( nFps > 0 &&
					nFps < SurvivorBotPerfLow.GetInt() )
				{
					// We have low perf at this spot, grab our position and angle
					Vector pos = GetAbsOrigin();
					QAngle ang = GetAbsAngles();

					// If we didn't move far away, then don't dump
					if ( ( pos - s_PerfCrawlLow_pos ).IsLengthGreaterThan( SurvivorBotPerfLowDist.GetFloat() ) ||
						nFps < s_PerfCrawlLow_fpsValue )
					{
						s_PerfCrawlLow_pos = pos;
						s_PerfCrawlLow_fpsValue = nFps;

						char chMsg[ 1024 ] = {0};
						static char const *szMsgExtra[4] = { "", "cmd2 ", "cmd3 ", "cmd4 " };

						FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSsPlayer )
						{
							ACTIVE_SPLITSCREEN_PLAYER_GUARD( iSsPlayer );
							C_BasePlayer *pPlayer = C_BasePlayer::GetLocalOrSpectatedPlayer();
							if ( !pPlayer )
								continue;

							pos = pPlayer->GetAbsOrigin();
							ang = pPlayer->GetAbsAngles();

							sprintf( chMsg + strlen( chMsg ), " %ssetpos %f %f %f; %ssetang %f %f %f;",
								szMsgExtra[ iSsPlayer ], pos.x, pos.y, pos.z,
								szMsgExtra[ iSsPlayer ], ang.x, ang.y, ang.z );
						}

						DevWarning( "Low Perf: %d fps: map %s; %s\n", nFps, engine->GetLevelName(), chMsg );
						PerfCrawlLow_Logged();
					}
				}
			}
		}
	}

	// Ensure that prediction is set properly for the jockey
	if ( ( IsJockeyVictim() || IsJockeyAttacker() ) && IsLocalPlayer( this ) && !m_bForceNoPrediction )
	{
		m_bForceNoPrediction = true;
 		ShutdownPredictable();
	}

	if ( !( IsJockeyVictim() || IsJockeyAttacker() ) && IsLocalPlayer( this ) && m_bForceNoPrediction )
	{
		m_bForceNoPrediction = false;
		InitPredictable( GetPredictionOwner() );
		SetGroundEntity( NULL ); // Cause a discontinuity
	}

	// Edge-trigger the setting of the visible client attach time
	if ( IsJockeyVictim() )
	{
		if ( m_fJockeyAttachTime == 0.0f )
		{
			m_fJockeyAttachTime = gpGlobals->curtime + z_jockey_attach_delay.GetFloat();
		}
	}
	else
	{
		m_fJockeyAttachTime = 0.0f;
	}


	UpdateSequences();
	UpdatePounceFlyLoop();
	UpdateTankEffects();

	// Jiggle bones freak out on the elevators because their movement isn't constant on the client.
	// The easiest solution is to disable jiggle bones while on moving elevators.
	C_FuncElevator *elevator = GetElevator();
	if ( elevator && elevator->IsMoving() )
	{
		DisableJiggleBones();
	}
	else
	{
		EnableJiggleBones();
	}



	if ( IsLocalPlayer( this ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( this );

		CSWeaponID lastWeaponID = m_lastActiveWeaponID;
		C_TerrorWeapon *activeWeapon = GetActiveTerrorWeapon();
		if ( !activeWeapon )
		{
			m_lastActiveWeaponID = WEAPON_NONE;
		}
		else
		{
			m_lastActiveWeaponID = activeWeapon->GetWeaponID();
		}

		if ( m_lastActiveWeaponID != lastWeaponID )
		{
			m_activeWeaponDuration.Start();
		}
	}

	// FIXME:  Maybe move all of this stuff into PreRender
	HACK_GETLOCALPLAYER_GUARD( "C_TerrorPlayer::Simulate" );

	SimulateLaserSight();

	bool bUpdateFlashlightVectors = false;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSsPlayer )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( iSsPlayer );
		if ( GetLocalOrInEyeTerrorPlayer() == this )
		{
			bUpdateFlashlightVectors = true;
			break;
		}
	}

	if ( bUpdateFlashlightVectors )
	{
		Vector vecPos = GetRenderOrigin() + m_vecViewOffset;
		int iMask = MASK_OPAQUE_AND_NPCS;
		iMask &= ~CONTENTS_HITBOX;
		iMask |= CONTENTS_WINDOW;

		Vector vecForward, vecRight, vecUp;

		if ( IsOnASurvivorTeam() && r_flashlight_attach_to_viewmodel.GetBool() )
		{
			C_BaseViewModel *pViewModel = GetViewModel();
			C_TerrorWeapon *pWeapon = GetActiveTerrorWeapon();

			if ( !pWeapon || !pViewModel )
			{
				EyeVectors( &vecForward, &vecRight, &vecUp );
			}
			else
			{
				Vector vecOrigin;
				QAngle angles;

				int iAttachment = -1;
				bool bDefaultFlashlightPos = false;
				m_flashlightOffset = vec3_origin;

				switch( pWeapon->GetSlot() )
				{
				case WEAPON_SLOT_PRIMARY:
				case WEAPON_SLOT_SECONDARY:
					iAttachment = pViewModel->LookupAttachment( "flashlight" );	
					break;

				default:
					bDefaultFlashlightPos = true;
					break;
				}

				if ( bDefaultFlashlightPos || ( GetMoveType() == MOVETYPE_LADDER ) )
				{
					// First aid kit, pills, molotov, and pipe bomb, or on ladder
					EyeVectors( &vecForward, &vecRight, &vecUp );
					vecPos = GetRenderOrigin() + m_vecViewOffset;
					m_flashlightOffset.x += 5;
					m_flashlightOffset.y -= 5;

					iAttachment = -1;	// clear attachment so we don't mess with flashlight position after this
				}

				if ( iAttachment != -1 )
				{
					pViewModel->GetAttachment( iAttachment, vecOrigin, angles );

					vecPos = vecOrigin; 
					AngleVectors( angles, &vecForward, &vecRight, &vecUp  );
				}
			}

			m_vecFlashlightOrigin = vecPos;
			m_vecFlashlightForward = vecForward;
			m_vecFlashlightRight = vecRight;
			m_vecFlashlightUp = vecUp;
		}
		else
		{
			Vector vecOrigin;
			QAngle angles;

			m_flashlightOffset = Vector( r_flashlightoffsetx.GetFloat(), r_flashlightoffsety.GetFloat(), r_flashlightoffsetz.GetFloat() );

			EyeVectors( &vecForward, &vecRight, &vecUp );
			vecPos = GetRenderOrigin() + m_vecViewOffset;

			const float FlashlightDistance = 64.0f; // raise flashlight if there's something closer than this
			const Vector FlashlightRaisedOffset( r_flashlightoffsetx.GetFloat(), r_flashlightoffsety.GetFloat(), r_flashlightoffsetz.GetFloat() );	// right, up, forward
			const Vector FlashlightLoweredOffset( r_flashlightoffsetright_low.GetFloat(), r_flashlightoffsetup_low.GetFloat(), r_flashlightoffsetforward_low.GetFloat() );	// right, up, forward
			Vector raisedPos = vecPos + FlashlightRaisedOffset.x * vecRight + FlashlightRaisedOffset.y * vecUp + FlashlightRaisedOffset.z * vecForward;
			Vector loweredPos = vecPos + FlashlightLoweredOffset.x * vecRight + FlashlightLoweredOffset.y * vecUp + FlashlightLoweredOffset.z * vecForward;

			m_vecFlashlightOrigin = vecPos;
			m_vecFlashlightForward = vecForward;
			m_vecFlashlightRight = vecRight;
			m_vecFlashlightUp = vecUp;

			trace_t trace;
			CTraceFilterSkipTwoEntities traceFilter( this, GetViewModel(), COLLISION_GROUP_NONE );
			UTIL_TraceHull( loweredPos, loweredPos + vecForward * FlashlightDistance, Vector( -4, -4, -4 ), Vector( 4, 4, 4 ), iMask, &traceFilter, &trace );
			if ( trace.DidHit() )
			{
				const float RaiseFraction = 0.9f;
				m_flashlightOffset = m_flashlightOffset * RaiseFraction + FlashlightRaisedOffset * (1 - RaiseFraction);
			}
			else
			{
				const float LowerFraction = 0.95f;
				m_flashlightOffset = m_flashlightOffset * LowerFraction + FlashlightLoweredOffset * (1 - LowerFraction);
			}
		}
	}

	// save off the position of our eyes for drawing the player name above our head
	m_playerNameZOffset = 0.0f;
	int eyeAttachment = GetEyeAttachment();
	if ( eyeAttachment > 0 )
	{
		Vector temp;
		GetAttachment( eyeAttachment, temp );
		m_playerNameZOffset = temp.z - GetRenderOrigin().z;
	}
	else
	{
		// Just use eye position z
		m_playerNameZOffset = EyePosition().z - GetAbsOrigin().z;
	}

	if ( !IsLocalPlayer( this ) || !cl_predict->GetBool() )
	{
		UpdateStillTimer();
	}

	SimulateFlashlight();
	SimulateFlashlightBounceLights();
	BaseClass::Simulate();

	return true;
}


//--------------------------------------------------------------------------------------------------------
// Turn off effects if we're going dormant
void C_TerrorPlayer::OnSetDormant( bool bDormant )
{
	if ( !bDormant )
		return;

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		ReleaseFlashlight();
		TurnOffFlashlight();
	}
	RemoveTerrorTeammateFlashlight( entindex() );

	for ( int i = 0 ; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		m_Glow[ i ].m_glowAlpha = 0.0f;
		m_Glow[ i ].m_isAbilityTarget = false;
		RemoveLaserSightEffect( i );
	}

	StopPounceFlyLoop();

	ParticleProp()->StopParticlesNamed( "blood_bleedout", true );
	ParticleProp()->StopParticlesNamed( "blood_incapacitated", true );

	if ( m_cigaretteParticleEffect.IsValid() )
	{
		m_cigaretteParticleEffect->StopEmission();
		m_cigaretteParticleEffect->SetRemoveFlag();
		m_cigaretteParticleEffect = NULL;
	}

	if ( m_ITVomitEffect.IsValid() )
	{
		m_ITVomitEffect->StopEmission();
		m_ITVomitEffect->SetRemoveFlag();
		m_ITVomitEffect = NULL;
	}

	if ( m_ITVomitScreenEffect.IsValid() )
	{
		m_ITVomitScreenEffect->StopEmission();
		m_ITVomitScreenEffect->SetRemoveFlag();
		m_ITVomitScreenEffect = NULL;
	}

	if ( m_smokeAttackEffect.IsValid() )
	{
		m_smokeAttackEffect->StopEmission();
		m_smokeAttackEffect->SetRemoveFlag();
		m_smokeAttackEffect = NULL;
	}

	if ( m_screenFireParticleEffect.IsValid() )
	{
		m_screenFireParticleEffect->StopEmission();
		m_screenFireParticleEffect->SetRemoveFlag();
		m_screenFireParticleEffect = NULL;
	}

	if ( m_speechVOIPParticleEffect.IsValid() )
	{
		m_speechVOIPParticleEffect->StopEmission();
		m_speechVOIPParticleEffect->SetRemoveFlag();
		m_speechVOIPParticleEffect = NULL;
	}

	if ( m_bBandageParticlesPossiblyExist )
	{
		ParticleProp()->StopParticlesNamed( "bandage_01", true );
		m_bBandageParticlesPossiblyExist = false;
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::ShouldDraw( void )
{
	if ( IsEffectActive(EF_NODRAW) || ( IsGhost() && C_BasePlayer::GetLocalPlayer() != this ) )
		return false;

	return BaseClass::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::RemoveLaserSightEffect( int nSlot )
{
	if ( m_pLaserSightEffect[nSlot] )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserSightEffect[nSlot] );
		m_pLaserSightEffect[nSlot] = NULL;
	}
	if ( m_pLaserSightEffectFP[nSlot] )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserSightEffectFP[nSlot] );
		m_pLaserSightEffectFP[nSlot] = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::SimulateLaserSight( void )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		if ( IsAlive() && IsOnASurvivorTeam() )
		{
			if ( C_BasePlayer::GetSplitScreenSlotForPlayer( this ) == hh )
			{
				// first person laser sight - remove 3rd person laser
				if ( m_pLaserSightEffect[hh] )
				{
					ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserSightEffect[hh] );
					m_pLaserSightEffect[hh] = NULL;
				}

				if ( IsInThirdPersonView() || ::input->CAM_IsThirdPerson() )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				if ( !r_draw_lasersight_1st_person.GetBool() )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				C_BaseViewModel *pViewModel = GetViewModel();

				CTerrorGun *pTerrorGun = ToTerrorGun( GetActiveWeapon() );

				if ( !pTerrorGun || !pTerrorGun->IsWeaponVisible() || !pViewModel || !pViewModel->ShouldDraw() )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				if ( !pTerrorGun->HasUpgrade( UPGRADE_WEAPON_LASER_SIGHT ) || pTerrorGun->GetSlot() != WEAPON_SLOT_PRIMARY )
				{	
					RemoveLaserSightEffect( hh );
					continue;
				}
					

				int iAttachment = pViewModel->LookupAttachment ( "flashlight" );			
				Assert( iAttachment > 0 );	// any weapon that gets here should have an attachment
				if ( iAttachment <= 0 )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				if ( !m_pLaserSightEffectFP[hh] )
				{
					m_pLaserSightEffectFP[hh] = ParticleProp()->Create( "weapon_laser_sight_FP", PATTACH_POINT_FOLLOW, iAttachment );
					ParticleProp()->AddControlPoint( m_pLaserSightEffectFP[hh], 1, this, PATTACH_CUSTOMORIGIN );
					ParticleProp()->AddControlPoint( m_pLaserSightEffectFP[hh], 2, this, PATTACH_CUSTOMORIGIN );
					ParticleProp()->AddControlPoint( m_pLaserSightEffectFP[hh], 3, this, PATTACH_CUSTOMORIGIN );
					m_pLaserSightEffectFP[hh]->SetDrawOnlyForSplitScreenUser( hh );	
				}

				Vector vecOrigin;
				QAngle angles;
				pViewModel->GetAttachment( iAttachment, vecOrigin, angles );

				Vector vecForward, vecRight, vecUp;
				AngleVectors( angles, &vecForward, &vecRight, &vecUp  );

				const float laserSightRange = 200000.0f;
				trace_t tr;
				Vector vecStartPos = vecOrigin;
				Vector vecEndPos = vecStartPos + ( vecForward * laserSightRange );

				//fixme - some weird FOV viewmodel stuff with the flashlight - having problems getting it to act properly in the real viewmodel FOV
				::FormatViewModelAttachment( this, vecStartPos, true );
				::FormatViewModelAttachment( this, vecEndPos, true );

				m_pLaserSightEffectFP[hh]->SetControlPoint( 1, vecStartPos );

				bool hideDot = false;

				// cast ray along actual bullet path to find end of laser ray
				Vector eyeForward;

				// include punch angles
				AngleVectors( ActualEyeAngles(), &eyeForward );

				// Calculate the how much towards our eye agle our gun is actually pointing.
				float offDot = vecForward.Dot( eyeForward );
				float eyeRatio = 1.f; // this would be pointing directly with our eye angles
				float epsilon = 0.03f; // how far off we can be before we stop drawing our pointer dot
				float maxOffRatio = 0.5f; // The view model has a little more movement then we can take advantage of, this is the max that we will use.

				if ( offDot + epsilon < 1.0f )
				{
					hideDot = true;
				}
				else
				{
					eyeRatio = 1.0f - maxOffRatio*( ( 1.0f - offDot ) / epsilon );
					
					// up our ratio by 15%, we would much rather point where we are looking. 
					eyeRatio = MIN( 1.0f, 1.15f*eyeRatio );
				}

				Vector traceStart = eyeRatio*(GetRenderOrigin() + m_vecViewOffset) + (1.f - eyeRatio)*vecOrigin;
				Vector traceEnd = traceStart + laserSightRange * ( eyeRatio*eyeForward + (1.f - eyeRatio)*vecForward );
				
				// When our view kicks up we want a little more variation then the animation has.
				// keep the vertical movement and we vary the rest in a random fashion
				{
					static float lastFireTime = gpGlobals->curtime;		
					static float kickMod = 0.f;

					if ( lastFireTime + GetTimeSinceLastFiredWeapon() < gpGlobals->curtime )
					{
						lastFireTime = gpGlobals->curtime;
						kickMod = random->RandomFloat( 0,2 );
					}
					else
					{
						kickMod *= ( 1.0f - gpGlobals->frametime );
					}
				
					Vector expectedEnd =  traceStart + laserSightRange*eyeForward;
					Vector kick = expectedEnd - traceEnd;
					kick.z = 0;
					traceEnd += kickMod*kick; // this should give us the full range of side to side kick - the up and down remains unmolsted.
				}

				// move the trace end erratically based on the aim error, we don't want the laser to seem too precise.
				{
					float aimError = pTerrorGun->GetCurrentSpread();
					const QAngle &scatter = pTerrorGun->GetTerrorWeaponData().GetPelletScatter();
					aimError += 0.20*scatter.Length();

					float time = gpGlobals->curtime;
					float xError = sin(3.98f*time);
					float yError = 0.5f*( sin(2.18f*time) + cos(3.33f*time) );
					float zError = cos(4.43f*time);

					float errorScale = 0.001f*( traceEnd - traceStart ).Length();
					
					traceEnd.x += aimError*xError*errorScale;
					traceEnd.y += aimError*yError*errorScale;
					traceEnd.z += aimError*zError*errorScale;
				}

				// this is where the laser points to.
				m_pLaserSightEffectFP[hh]->SetControlPoint( 3, vecStartPos + ( vecForward * 32 ) );

				// Trace where we are trying to aim at.
				UTIL_TraceLine( traceStart, traceEnd, MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

				// see if we are on a crazy slope.
				trace_t tr_ground;
				UTIL_TraceLine( GetAbsOrigin() + Vector(0, 0, 32), GetAbsOrigin() + Vector(0, 0, -32), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr_ground );

				Vector vecVel = GetLocalVelocity();
				vecVel.z = 0.0f;
				float flSpeed = vecVel.Length2D();

				// If our trace is short and we are on a crazy slope then just bail.
				// are we climbing a crazy slope?
				if( tr_ground.fraction != 1.0f &&
					tr_ground.plane.normal[2] < 0.85f && 
					flSpeed > 1.05f*SURVIVOR_LIMP_RUN_SPEED &&
					tr.fraction*laserSightRange < 196.f )
				{
					hideDot = true;
				}
				else
				{
					if ( tr.startsolid )
					{
						hideDot = true;
						
						// we don't need to show the laser at all
						m_pLaserSightEffectFP[hh]->SetControlPoint( 3, vecStartPos );
					}

					if ( !tr.DidHit() || tr.surface.flags & SURF_SKY )
					{
						hideDot = true;
					}
				}

				if ( hideDot )
				{
					m_pLaserSightEffectFP[hh]->SetControlPoint( 2, vecStartPos );
				}
				else
				{
					m_pLaserSightEffectFP[hh]->SetControlPoint( 2, tr.endpos );
				}
			}
			else
			{
				// 3rd person laser sight - remove 1st person laser
				if ( m_pLaserSightEffectFP[hh] )
				{
					ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserSightEffectFP[hh] );
					m_pLaserSightEffectFP[hh] = NULL;
				}

				if ( !r_draw_lasersight_3rd_person.GetBool() )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				CTerrorGun *pWeapon = ToTerrorGun( GetActiveWeapon() );
				if ( !pWeapon )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				if ( !pWeapon->ShouldDrawThisOrWorldModelClone() || pWeapon->IsReloading() || pWeapon->IsInMeleeAttack() || pWeapon->GetSlot() != WEAPON_SLOT_PRIMARY )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				if ( !pWeapon->HasUpgrade( UPGRADE_WEAPON_LASER_SIGHT ) )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				Vector vecOrigin;
				QAngle angles;

				pWeapon->EnsureCorrectRenderingModel();
				int iAttachment = pWeapon->GetFlashlightAttachment();
				if ( iAttachment <= 0 )
				{
					RemoveLaserSightEffect( hh );
					continue;
				}

				pWeapon->GetAttachment( iAttachment, vecOrigin, angles );

				Vector vForward;
				Vector vRight;
				Vector vUp;
				AngleVectors( angles, &vForward, &vRight, &vUp );

				trace_t tr;
				UTIL_TraceLine( vecOrigin, vecOrigin + (vUp * 10000), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );
	//			NDebugOverlay::Line( tr.startpos, tr.endpos, 0, 255, 0, false, 0.1f );

				if ( !m_pLaserSightEffect[hh] )
				{
					m_pLaserSightEffect[hh] = ParticleProp()->Create( "weapon_laser_sight", PATTACH_POINT_FOLLOW, iAttachment );
					ParticleProp()->AddControlPoint( m_pLaserSightEffect[hh], 1, this, PATTACH_CUSTOMORIGIN );
					ParticleProp()->AddControlPoint( m_pLaserSightEffect[hh], 2, this, PATTACH_CUSTOMORIGIN );
					m_pLaserSightEffect[hh]->SetControlPoint( 1, tr.startpos );
					m_pLaserSightEffect[hh]->SetControlPoint( 2, tr.endpos );
					m_pLaserSightEffect[hh]->SetControlPointForwardVector ( 1, vUp );
					m_pLaserSightEffect[hh]->SetDrawOnlyForSplitScreenUser( hh );
				}

				if ( m_pLaserSightEffect[hh] )
				{
					m_pLaserSightEffect[hh]->SetControlPoint( 1, tr.startpos );
					m_pLaserSightEffect[hh]->SetControlPoint( 2, tr.endpos );
					m_pLaserSightEffect[hh]->SetControlPointForwardVector ( 1, vUp );
					Vector vecImpactY, vecImpactZ;
					VectorVectors( tr.plane.normal, vecImpactY, vecImpactZ ); 
					vecImpactY *= -1.0f;
					m_pLaserSightEffect[hh]->SetControlPointOrientation( 2, vecImpactY, vecImpactZ, tr.plane.normal );
				}
			}
		}
		else
		{
			RemoveLaserSightEffect( hh );
		}
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool C_TerrorPlayer::FlashlightTurnOn( bool playSound )
{
	if( IsAlive() )
	{
		if ( !CanUseFlashlight() )
			return false;

		// don't do this twice
		if ( IsEffectActive( EF_DIMLIGHT ) )
			return false;

		AddEffects( EF_DIMLIGHT );
		if ( playSound && prediction->IsFirstTimePredicted() )
		{
			EmitSound( "Player.FlashlightOn" );
		}

		return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void C_TerrorPlayer::FlashlightTurnOff( bool playSound )
{
	// don't do this twice
	if ( !IsEffectActive( EF_DIMLIGHT ) )
		return;

	RemoveEffects( EF_DIMLIGHT );

	if( IsAlive() && playSound && prediction->IsFirstTimePredicted() )
	{
		EmitSound( "Player.FlashlightOff" );
	}
}


void C_TerrorPlayer::UpdateFlashlightImpulse( void )
{
	if ( GetImpulse() == 100 && GetTeamNumber() == TEAM_SURVIVOR )
	{
		if ( IsEffectActive( EF_DIMLIGHT ) )
		{
			FlashlightTurnOff( true );
		}
		else
		{
			FlashlightTurnOn( true );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::SimulateFlashlight( void )
{
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		if ( C_BasePlayer::GetLocalPlayer() != this ) // One of the other 3 survivors, this is not me
		{
			// If we're in-eye spectating this player, turn off the 3rd person flashlight particles
			if ( GetLocalOrInEyeTerrorPlayer() == this ) // If we're spectating them in first person
			{
				// !!! Is this a bug? Won't the first person particle system go away?
				ReleaseFlashlight(); // Disable 1st and 3rd person flashlight particles
			}
			else if ( ( IsEffectActive( EF_DIMLIGHT ) || TerrorTeammateMuzzleFlashActive( entindex() ) ) &&
				r_draw_flashlight_3rd_person.GetBool() && IsOnASurvivorTeam() )
			{
				TurnOffFlashlight(); // Turn off 1st person flashlight

				CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
				if ( !pWeapon || !pWeapon->ShouldDrawThisOrWorldModelClone() ) // If they have no weapon
				{
					ReleaseFlashlight(); // Disable 1st and 3rd person flashlight particles
					continue;
				}

				Vector vecOrigin;
				QAngle angles;

				int iAttachment = pWeapon->GetFlashlightAttachment();
				if ( iAttachment <= 0 ) // If no flashlight attachment
				{
					// TODO: First aid kit, pills, molotov, and pipe bomb don't have flashlight attachments.  Do we want an off-hand flashlight then?
					ReleaseFlashlight(); // Disable 1st and 3rd person flashlight particles
					continue;
				}

				pWeapon->EnsureCorrectRenderingModel();
				pWeapon->GetAttachment( iAttachment, vecOrigin, angles );

				Vector vForward;
				Vector vRight;
				Vector vUp;
				AngleVectors( angles, &vForward, &vRight, &vUp );

				if ( IsEffectActive( EF_DIMLIGHT ) )
				{
					trace_t tr;
					UTIL_TraceLine( vecOrigin, vecOrigin + (vUp * r_flashlight_3rd_person_range.GetFloat() ), MASK_SHOT & (~CONTENTS_HITBOX), this, COLLISION_GROUP_NONE, &tr );
					//NDebugOverlay::Line( tr.startpos, tr.endpos, 0, 0, 255, true, 0.1f );

					// Create the 3rd person flashlight particle system if it doesn't exist
					if ( !m_pFlashlightEffect[hh] )
					{
						m_pFlashlightEffect[hh] = ParticleProp()->Create( "flashlight_thirdperson", PATTACH_POINT_FOLLOW, iAttachment );
						ParticleProp()->AddControlPoint( m_pFlashlightEffect[hh], 1, this, PATTACH_CUSTOMORIGIN );
						ParticleProp()->AddControlPoint( m_pFlashlightEffect[hh], 2, this, PATTACH_CUSTOMORIGIN );
						ParticleProp()->AddControlPoint( m_pFlashlightEffect[hh], 3, GetLocalPlayer(), PATTACH_EYES_FOLLOW );
						m_pFlashlightEffect[hh]->SetDrawOnlyForSplitScreenUser( hh );
					}

					m_pFlashlightEffect[hh]->SetControlPoint( 1, vecOrigin );
					m_pFlashlightEffect[hh]->SetControlPoint( 2, tr.endpos );
					m_pFlashlightEffect[hh]->SetControlPointForwardVector ( 1, vUp );
				}
				else
					ReleaseFlashlight();
				// DX12: the beam particle points along the attachment's up axis; project the spot the same way.
				UpdateTerrorTeammateFlashlight( entindex(), vecOrigin, vUp, vRight, -vForward );
			}
			else // Else, their flashlight is off
			{
				TurnOffFlashlight(); // Turn off 1st person flashlight
				ReleaseFlashlight(); // Disable 1st and 3rd person flashlight particles
			}
		}
		// Else, this is me, my flashlight is on, and this is for my split screen slot
		else if ( IsEffectActive( EF_DIMLIGHT ) && GetTeamNumber() == TEAM_SURVIVOR && C_BasePlayer::GetSplitScreenSlotForPlayer( this ) == hh )
		{
			int iAttachment = -1;
			C_BaseViewModel *pViewModel = GetViewModel();
			CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();

			if ( !pWeapon || !pViewModel || !pViewModel->ShouldDraw() || !pWeapon->IsWeaponVisible() )
			{
				ReleaseFlashlight();
				continue;
			}

			if ( pWeapon->m_helpingHandState == CTerrorWeapon::HELPING_HAND_EXTENDING || pWeapon->m_helpingHandState == CTerrorWeapon::HELPING_HAND_LOOPING )
			{
				// The weapon is not pointed in the right direction when we're holding out a hand, so the flashlight is coming from our eyes.  Skip the beam.
			}
			else
			{
				iAttachment = pViewModel->LookupAttachment ( "flashlight" );
			}

			if ( iAttachment <= 0 )
			{
				// TODO: First aid kit, pills, molotov, and pipe bomb don't have flashlight attachments.  Do we want an off-hand flashlight then?
				ReleaseFlashlight();
				continue;
			}
			
			// Create the 1st person flashlight particle system if it doesn't exist
			if ( !m_pFlashlightEffectFP[hh] )
			{
				m_pFlashlightEffectFP[hh] = ParticleProp()->Create( "flashlight_firstperson", PATTACH_POINT_FOLLOW, iAttachment );
				m_pFlashlightEffectFP[hh]->SetDrawOnlyForSplitScreenUser( hh );
				ParticleProp()->AddControlPoint( m_pFlashlightEffectFP[hh], 1, this, PATTACH_CUSTOMORIGIN );
				ParticleProp()->AddControlPoint( m_pFlashlightEffectFP[hh], 2, this, PATTACH_CUSTOMORIGIN );
				ParticleProp()->AddControlPoint( m_pFlashlightEffectFP[hh], 3, GetLocalOrInEyeTerrorPlayer(), PATTACH_ABSORIGIN_FOLLOW );
			}

			trace_t tr;
			Vector vecStartPos, vecEndPos;
			vecStartPos = m_vecFlashlightOrigin;
			vecEndPos = m_vecFlashlightOrigin + ( m_vecFlashlightForward * 32);

			//fixme - some weird FOV viewmodel stuff with the flashlight - having problems getting it to act properly in the real viewmodel FOV
			::FormatViewModelAttachment( this, vecStartPos, true );
			::FormatViewModelAttachment( this, vecEndPos, true );

			UTIL_TraceLine( vecStartPos, vecEndPos, MASK_SHOT & (~CONTENTS_HITBOX), this, COLLISION_GROUP_NONE, &tr );
			m_pFlashlightEffectFP[hh]->SetControlPoint( 1, tr.startpos );
			m_pFlashlightEffectFP[hh]->SetControlPoint( 2, tr.endpos );
		}
		else if ( m_pFlashlightEffectFP[hh] ) // Else, this is me and I am either not a survivor, have my flashlight off, or this is not my split screen slot
		{
			ParticleProp()->StopEmissionAndDestroyImmediately( m_pFlashlightEffectFP[hh] );
			m_pFlashlightEffectFP[hh] = NULL;
		}
	}

	// A teammate's spot stays only while its third-person beam was updated this frame.
	if ( C_BasePlayer::GetLocalPlayer() != this )
		RemoveTerrorTeammateFlashlight( entindex(), true );
}


//--------------------------------------------------------------------------------------------------------

static ConVar cl_survivor_light_offset_x( "cl_survivor_light_offset_x", "5", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_offset_y( "cl_survivor_light_offset_y", "2", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_offset_z( "cl_survivor_light_offset_z", "5", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_brightness( "cl_survivor_light_brightness", "4", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_radius( "cl_survivor_light_radius", "12", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_debug( "cl_survivor_light_debug", "0", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_enable( "cl_survivor_light_enable", "1", FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_cone( "cl_survivor_light_cone", "0" /*"160"*/, FCVAR_DEVELOPMENTONLY );
static ConVar cl_survivor_light_rot( "cl_survivor_light_rot", "0", FCVAR_DEVELOPMENTONLY );

// Adds an elight to survivors to help distinguish them from the horde
void C_TerrorPlayer::SimulateFlashlightBounceLights()
{
	//Spitter gets green glow from spit
	if( IsAlive() && IsA( ZOMBIE_SPITTER ) && !IsGhost() )
	{
		if ( m_pFlashlightBounceLight == NULL )
		{
			m_pFlashlightBounceLight = effects->CL_AllocElight( LIGHT_INDEX_PLAYER_BRIGHT + index );
		}
		Assert( m_pFlashlightBounceLight );

		m_pFlashlightBounceLight->m_pExclusiveLightReceiver = GetClientRenderable();

		int iLightAttachment = LookupAttachment( "mouth" );
		Vector origin;
		QAngle angles;
		if( !GetAttachment( iLightAttachment, origin, angles ) )
		{
			return;
		}

		// Make it a spotlight facing the character
		Vector vecForward, vecRight, vecUp;
		AngleVectors( angles, &vecForward, &vecRight, &vecUp );

		Vector pos = origin + 16.0 * vecForward + 
			vecRight + 
			-10.0 * vecUp;

		m_pFlashlightBounceLight->origin = pos;
		m_pFlashlightBounceLight->radius = 32.0f;
		m_pFlashlightBounceLight->decay = 0.0f;

		Vector dir = -vecForward;
		//Vector dir = vecRight + -8 * vecForward; // for whatever reason the vecRight direction of the attachment points towards the character
		dir.NormalizeInPlace();
		m_pFlashlightBounceLight->m_Direction = dir;
		m_pFlashlightBounceLight->m_OuterAngle = 0;
		m_pFlashlightBounceLight->m_InnerAngle = 0;

		if( cl_survivor_light_debug.GetBool() )
		{
			NDebugOverlay::Axis( pos, angles, 10.0f, true, 0.0f );
			NDebugOverlay::Line( pos, pos + 10.0f * dir, 255, 255, 0, true, 0.0f );
		}

		m_pFlashlightBounceLight->die = gpGlobals->curtime + 1e6;	// make sure the light never dies

		// green color
		m_pFlashlightBounceLight->color.r = 122;
		m_pFlashlightBounceLight->color.g = 207;
		m_pFlashlightBounceLight->color.b = 57;
		m_pFlashlightBounceLight->color.exponent = 5.0;
		return;
	}

	if( !IsASurvivorTeam( GetTeamNumber() ) ||
		IsLocalPlayer( this ) ||
		!IsAlive() ||
		!IsEffectActive( EF_DIMLIGHT ) ||
		IsPounceVictim() ||
		IsJockeyVictim() ||
		IsHangingFromLedge() ||
		IsPummelVictim() ||
		!cl_survivor_light_enable.GetBool() )
	{
		// Only 3rd-person survivors get a light, and only if their flashlight is on.
		// Otherwise, kill their light:
		if ( m_pFlashlightBounceLight )
		{
			m_pFlashlightBounceLight->color.r = 0;
			m_pFlashlightBounceLight->color.g = 0;
			m_pFlashlightBounceLight->color.b = 0;
			m_pFlashlightBounceLight->color.exponent = 1;
			m_pFlashlightBounceLight->die = -1.0f;
			m_pFlashlightBounceLight->radius = 0.0f;
		}
		return;
	}

	if ( m_pFlashlightBounceLight == NULL )
	{
		m_pFlashlightBounceLight = effects->CL_AllocElight( LIGHT_INDEX_PLAYER_BRIGHT + index );
	}
	Assert( m_pFlashlightBounceLight );

	m_pFlashlightBounceLight->m_pExclusiveLightReceiver = GetClientRenderable();

	int iLightAttachment = LookupAttachment( "survivor_light" );
	Vector origin;
	QAngle angles;
	if( !GetAttachment( iLightAttachment, origin, angles ) )
	{
		return;
	}

	// Make it a spotlight facing the character
	Vector vecForward, vecRight, vecUp;
	AngleVectors( angles, &vecForward, &vecRight, &vecUp );

	Vector pos = origin + cl_survivor_light_offset_x.GetFloat() * vecForward + 
		cl_survivor_light_offset_y.GetFloat() * vecRight + 
		cl_survivor_light_offset_z.GetFloat() * vecUp;

	m_pFlashlightBounceLight->origin = pos;
	m_pFlashlightBounceLight->radius = cl_survivor_light_radius.GetFloat();
	m_pFlashlightBounceLight->decay = 0.0f;

	Vector dir = vecRight + cl_survivor_light_rot.GetFloat() * vecForward; // for whatever reason the vecRight direction of the attachment points towards the character
	dir.NormalizeInPlace();
	m_pFlashlightBounceLight->m_Direction = dir;
	m_pFlashlightBounceLight->m_OuterAngle = cl_survivor_light_cone.GetFloat();
	m_pFlashlightBounceLight->m_InnerAngle = m_pFlashlightBounceLight->m_OuterAngle;

	if( cl_survivor_light_debug.GetBool() )
	{
		NDebugOverlay::Axis( pos, angles, 10.0f, true, 0.0f );
		NDebugOverlay::Line( pos, pos + 10.0f * dir, 255, 255, 0, true, 0.0f );
	}

	m_pFlashlightBounceLight->die = gpGlobals->curtime + 1e6;	// make sure the light never dies

	// warm color
	m_pFlashlightBounceLight->color.r = 255;
	m_pFlashlightBounceLight->color.g = 192;
	m_pFlashlightBounceLight->color.b = 64;
	m_pFlashlightBounceLight->color.exponent = cl_survivor_light_brightness.GetInt();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::RemoveFlashlightBounceLight()
{
	if( m_pFlashlightBounceLight )
	{
		m_pFlashlightBounceLight->die = gpGlobals->curtime;
	}
	m_pFlashlightBounceLight = NULL;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::GetFlashlightOffset( const Vector &vecForward, const Vector &vecRight, const Vector &vecUp, Vector *pVecOffset ) const
{
	if ( IsOnASurvivorTeam() )
	{
		*pVecOffset = m_flashlightOffset.y * vecUp + m_flashlightOffset.x * vecRight + m_flashlightOffset.z * vecForward;
		return;
	}

	return BaseClass::GetFlashlightOffset( vecForward, vecRight, vecUp, pVecOffset );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if this object can be +used by the player
 */
bool C_TerrorPlayer::IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps )
{
	if ( pEntity && !pEntity->IsDormant() )
	{
		// TERROR: only living survivors can +use incapacitated survivors
		C_TerrorPlayer *pPlayer = ToTerrorPlayer(pEntity);
		if ( pPlayer && pPlayer->IsIncapacitatedRevivable() && pPlayer->IsOnASurvivorTeam() )
		{
			if ( !IsAlive() || !IsOnASurvivorTeam() )
			{
				return false;
			}
		}

		if ( pEntity->IsPlayer() && pEntity->GetTeamNumber() != GetTeamNumber() )
			return false;

		int caps = pEntity->ObjectCaps();
		if ( requiredCaps & FCAP_USEABLE_BY_INFECTED )
		{
			return (caps & FCAP_USEABLE_BY_INFECTED) != 0;
		}

		if ( caps & (FCAP_IMPULSE_USE|FCAP_CONTINUOUS_USE|FCAP_ONOFF_USE|FCAP_DIRECTIONAL_USE) )
		{
			if ( (caps & requiredCaps) == requiredCaps )
			{
				// TERROR: weapons that are held shouldn't show up
				C_BaseCombatWeapon *weapon = pEntity->MyCombatWeaponPointer();
				if ( weapon && weapon->GetOwner() )
				{
					return false;
				}

				return true;
			}
		}
	}

	return false;
}

#define SURVIVOR_USE_GLOW_RANGE	500.0f

//--------------------------------------------------------------------------------------------------------
C_BaseEntity *C_TerrorPlayer::FindNearbyTankBreakable( void )
{
	Vector eyePosition;
	Vector eyeForward;
	EyePositionAndVectors( &eyePosition, &eyeForward, NULL, NULL );

	trace_t tr;
	// Search for objects in a sphere, skipping visibility trace
	Vector searchCenter = eyePosition;

	CBaseEntity *pNearest = NULL;
	CBaseEntity *pObject = NULL;
	float nearestDot = 0.9f;
	const float useRange = SURVIVOR_USE_GLOW_RANGE;

	for ( CEntitySphereQuery sphere( searchCenter, useRange ); ( pObject = sphere.GetCurrentEntity() ) != NULL; sphere.NextEntity() )
	{
		if ( !pObject )
			continue;

		if ( !IsUseableEntity( pObject, FCAP_USEABLE_BY_INFECTED ) )
			continue;

		// see if it's more roughly in front of the player than previous guess
		Vector testPos;
		Vector point;
		trace_t trAABBPoint;
		Vector objMins, objMaxs;
		pObject->CollisionProp()->WorldSpaceAABB( &objMins, &objMaxs );
		if ( IntersectRayWithBox( searchCenter, eyeForward*useRange, objMins, objMaxs, 1.0f, &trAABBPoint ) )
		{
			testPos = trAABBPoint.endpos;
		}
		else
		{
			Vector end = searchCenter + eyeForward * useRange * 0.5;
			CalcClosestPointOnLineSegment( pObject->WorldSpaceCenter(), searchCenter, end, testPos );
		}
		pObject->CollisionProp()->CalcNearestPoint( testPos, &point );

		Vector dir = point - searchCenter;
		VectorNormalize(dir);
		float dot = DotProduct( dir, eyeForward );

		if ( dot > nearestDot )
		{
			pNearest = pObject;
			nearestDot = dot;
		}
	}

	return pNearest;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Update this client's targetid entity
 */
void C_TerrorPlayer::UpdateUseTarget( void )
{
	MEM_ALLOC_CREDIT();
	// Clear old target and find a new one
	int previousUseEntIndex = m_useEntIndex;
	m_useEntIndex = 0;
	m_potentialUseEntIndex = 0;
	m_hTargetGasNozzle = NULL;

	if ( !IsLocalPlayer( this ) || !IsAlive() )
		return;

	if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
		if ( pWeapon && pWeapon->GetWeaponID() == WEAPON_GASCAN )
		{
			C_BaseEntity *pEnt = GetEntityIAmPerformingActionOn();
			if ( !pEnt )
			{
				CBaseBackpackItem *pBackpackItem = static_cast<CBaseBackpackItem*>( pWeapon );
				pEnt = pBackpackItem->GetTargetEntity( this, CBaseBackpackItem::PERFORM_ACTION_ON_SELF );
			}
			if ( pEnt )
			{
				CPointPropUseTarget *pUseTarget = dynamic_cast<CPointPropUseTarget*>( pEnt );
				if ( pUseTarget )
				{
					m_hTargetGasNozzle = pUseTarget->GetGasNozzle();
				}
			}
		}
	}

	float flMaxUseRange = SURVIVOR_USE_GLOW_RANGE;

	bool bInPreferredRange = false;
	C_BaseEntity * RESTRICT useEntity = FindUseEntity( flMaxUseRange, PLAYER_USE_RADIUS, 0.f, &bInPreferredRange );

	if ( useEntity )
	{
		switch ( useEntity->GetUseType( this ) )
		{
		case USE_DUPLICATE:
		case USE_DOWNGRADE:
			bInPreferredRange = false;	// still glow, but not as a usable item
			break;
		case USE_NO_GLOW:
			{
				return;
			}			

		default:
			break;
		}
	}

	if ( bInPreferredRange && useEntity )
	{
		if ( useEntity )
		{
			m_useEntIndex = useEntity->entindex();

			if ( m_useEntIndex != previousUseEntIndex )
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "use_target" );
				if ( event )
				{
					const char *pFullName = STRING( useEntity->GetClassname() );
					const char *pShortName = Q_stristr( pFullName, " " );
					const char *pName = pShortName ? pShortName+1 : pFullName;
					event->SetString( "classname", pName );
					event->SetInt( "targetid", useEntity->entindex() );
					event->SetBool( "isprop", (useEntity->ObjectCaps() & FCAP_ENABLE_GLOW) ? true : false );
					gameeventmanager->FireEventClientSide( event );
				}
			}
		}
		else
		{
			return;
		}

	}
	else
	{
		if ( m_useEntIndex != previousUseEntIndex )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "use_target" );
			if ( event )
			{
				event->SetString( "classname", "" );
				event->SetInt( "targetid", 0 );
				gameeventmanager->FireEventClientSide( event );
			}
		}
	}

	C_BaseEntity *glowEntity = useEntity;

	if ( glowEntity && glowEntity->IsPlayer() )
	{
		glowEntity = NULL;
	}

	if ( !IsASurvivorTeam( GetTeamNumber() ) )
	{
		glowEntity = NULL;

		if ( IsA( ZOMBIE_TANK ) )
		{
			// Look for nearby tank walls
			glowEntity = FindNearbyTankBreakable();
		}
	}

	if ( glowEntity )
	{
		glowEntity = glowEntity->GetGlowEntity();
	}

	if ( glowEntity && !glowEntity->IsAbleToGlow() )
	{
		glowEntity = NULL;
	}

	for ( int i=m_potentiallyUsableEntities.Count()-1; i>=0; --i )
	{
		C_BaseEntity *ent = m_potentiallyUsableEntities[i];
		if ( ( !ent ) || ( ent != glowEntity ) )
		{
			m_potentiallyUsableEntities.FastRemove( i );
		}
	}

	if ( glowEntity )
	{
		m_potentialUseEntIndex = glowEntity->entindex();

		if ( !m_potentiallyUsableEntities.HasElement( glowEntity ) )
		{
			m_potentiallyUsableEntities.AddToTail( glowEntity );
		}
	}


	// update my stared-at entity for lookat purposes, but only do this if I am 
	// a survivor and the entity is something that can glow (eg not a player)
	if ( GetTeamNumber() == TEAM_SURVIVOR )
	{
		C_BaseEntity *pOldStaredAt = m_hStaredAtObject.Get();
		const float stareInterval = SurvivorAutoLookVocalizationDelay.GetFloat();
		if (  glowEntity && useEntity &&
			pOldStaredAt == useEntity )
		{
			bool bInSmartlookRadius = (useEntity->GetAbsOrigin() - ( GetAbsOrigin() + GetEyeOffset() )).LengthSqr() <= ( PLAYER_SMARTLOOK_RADIUS * PLAYER_SMARTLOOK_RADIUS );
			C_BaseEntity *pMentionedObject = m_hLastMentionedStaredAtObject.Get();
			if ( useEntity != pMentionedObject && bInSmartlookRadius &&
				m_fStaredAtStartTime + stareInterval < gpGlobals->curtime	)
			{
				// if we're staring at the same thing we used to stare at and have done it for more than a second,
				// but we haven't said anything about it recently, network it over.
				// CLIENT COMMAND SMARTLOOK
				engine->ClientCmd_Unrestricted( "vocalize smartlook auto" );
				m_hLastMentionedStaredAtObject=useEntity;
			}

			m_hStaredAtObject = useEntity;
		}
		else
		{	// we have a new stared-at object (or none at all)
			m_hStaredAtObject = useEntity;
			m_fStaredAtStartTime = gpGlobals->curtime;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetNoiseLevel( void ) const
{
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		if ( GlowForce.GetBool() )
		{
			return GlowForce.GetFloat();
		}
	}

	if ( IsIT() )
	{
		return 255.0f;
	}

	// calculate our decayed noise level
	float level = m_noiseLevel;
	float maxLevel = m_noiseLevel;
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

		if ( level > 0.0f )
		{
			level = level * 255 / maxLevel;	// all noises are bright - only affect scaling speed
		}
	}

	return level;
}


//--------------------------------------------------------------------------------------------------------
void SetEntityAlpha( C_BaseEntity *ent, int alpha )
{
	if ( !ent )
		return;

	if ( alpha < 255 )
	{
		ent->SetRenderMode( kRenderTransAlpha );
	}
	else
	{
		ent->SetRenderMode( kRenderNormal );
	}

	ent->SetRenderAlpha( alpha );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return our pain-pill-induced health buffer	
 */
float C_TerrorPlayer::GetHealthBuffer( void ) const
{
	// calculate our decayed pain-pill health buffer
	float buffer = m_healthBuffer;
	if (buffer > 0.0f)
	{
		float decayTime = gpGlobals->curtime - m_healthBufferTime;
		buffer -= decayTime * PainPillsDecayRate.GetFloat();
		buffer = MAX( buffer, 0.0f );
	}

	return buffer;
}


int C_TerrorPlayer::GetActualHealth( void ) const
{
	return GetHealth() + GetHealthBuffer();
}


//--------------------------------------------------------------------------------------------------------
ZombieClassType C_TerrorPlayer::GetClass( void ) const
{
	return m_zombieClass;
}


//--------------------------------------------------------------------------------------------------------
ZombieClassStateType C_TerrorPlayer::GetClassState( void ) const
{
	return m_zombieState;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::SetClassState( ZombieClassStateType newState ) 
{
	if ( m_zombieState == newState )
		return;

	m_zombieState = newState;
	if ( m_zombieState == ZOMBIE_STATE_NORMAL )
		OnZombieStateNormal();
	else if ( m_zombieState == ZOMBIE_STATE_ALERT )
		OnZombieStateAlert();
	else if ( m_zombieState == ZOMBIE_STATE_ENGAGED )
		OnZombieStateEngaged();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnZombieStateNormal( void )
{
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnZombieStateAlert( void )
{
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnZombieStateEngaged( void )
{
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsA( ZombieClassType type ) const
{
	return GetTeamNumber() == TEAM_ZOMBIE && (type == m_zombieClass);
}


//--------------------------------------------------------------------------------------------------------
C_BaseAbility *C_TerrorPlayer::GetCustomAbility( void ) 
{
	return m_customAbility.Get(); 
}


//--------------------------------------------------------------------------------------------------------
const C_BaseAbility *C_TerrorPlayer::GetCustomAbility( void ) const
{
	return m_customAbility.Get(); 
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::CreateMove( float flInputSampleTime, CUserCmd *pCmd )
{
	bool ret = BaseClass::CreateMove( flInputSampleTime, pCmd );

	if ( IsPounceVictim() || IsPouncing() || IsPummeling() || IsPummelVictim() )
	{
		pCmd->viewangles[PITCH] = MAX( 20, pCmd->viewangles[PITCH] );
	}
	else if ( GetUseEntity() && m_currentViewDistance == 0.0f )
	{
		C_BaseMountedWeapon *pMountedWeapon = GetMountedWeapon();
		if ( pMountedWeapon )
		{
			QAngle eyeAngles;
			engine->GetViewAngles( eyeAngles );
			QAngle angleDiff = eyeAngles - pMountedWeapon->m_initialAngles;
			angleDiff[YAW] = AngleNormalize( angleDiff[YAW] );
			angleDiff[PITCH] = AngleNormalize( angleDiff[PITCH] );
			angleDiff[ROLL] = 0.0f;

			angleDiff[YAW] = clamp( angleDiff[YAW], -pMountedWeapon->m_maxYaw, pMountedWeapon->m_maxYaw );
			angleDiff[PITCH] = clamp( angleDiff[PITCH], pMountedWeapon->m_minPitch, pMountedWeapon->m_maxPitch );

			eyeAngles = pMountedWeapon->m_initialAngles + angleDiff;
			engine->SetViewAngles( eyeAngles );
			pCmd->viewangles = eyeAngles;
		}
	}
	else if ( m_focusOnTeammate )
	{
		C_TerrorPlayer *teammateInFocus = GetPlayerByCharacter( m_teammateInFocus );
		if ( teammateInFocus != 0 )
		{
			float baseSpeed = TeammateInFocusSpeed.GetFloat() * flInputSampleTime;
			Vector self = GetAbsOrigin();
			Vector teamMate = teammateInFocus->GetOldOrigin(); // use the old origin for the teammate, its less "jumpy"
			if ( teammateInFocus->IsIncapacitatedOnGround() )
			{
				teamMate.z -= 42.0f; // offset the player pos when they are down since its just an animation
			}
			Vector toTeamMate = self - teamMate;
			vec_t distToTeamMate = MAX( toTeamMate.Length(), 1.0f );

			// adjust the pitch
			float pitchAngle = RAD2DEG( atan( (self.z - teamMate.z) / distToTeamMate ) );
			if ( pCmd->viewangles[PITCH] != pitchAngle )
			{
				float pitchSpeed = ( ( 1.0f - abs( pCmd->viewangles[PITCH] - pitchAngle ) / 360.0f ) ) * baseSpeed;
				pCmd->viewangles[PITCH] = Lerp( pitchSpeed, pCmd->viewangles[PITCH], pitchAngle );
			}

			// adjust the yaw
			toTeamMate.z = 0;
			toTeamMate.NormalizeInPlace();

			float dot = toTeamMate.Dot( Vector( -1.0f, 0.0f, 0.0f ) );
			if ( dot != 0.f )
			{
				float yawAngle = RAD2DEG( acos( dot ) );
				if ( pCmd->viewangles[YAW] != yawAngle )
				{
					if ( 0.f < toTeamMate.y )
					{
						yawAngle = -yawAngle;
					}

					yawAngle = pCmd->viewangles[YAW] + AngleDistance( yawAngle, pCmd->viewangles[YAW] );

					float yawSpeed = ( ( 1.0f - abs( pCmd->viewangles[YAW] - yawAngle ) / 360.0f ) ) * baseSpeed;
					pCmd->viewangles[YAW] = Lerp( yawSpeed, pCmd->viewangles[YAW], yawAngle );
				}
			}

			// the user moved their view intentionally, so stop locking on the player in peril
			if ( TeammateInFocusStickyness.GetInt() < ( abs( pCmd->mousedx ) + abs( pCmd->mousedy ) ) )
			{
				m_focusOnTeammate = false;
				m_teammateInFocus = INVALID_SURVIVOR_CHARACTER;
			}
		}
		else
		{
			m_focusOnTeammate = false;
			m_teammateInFocus = INVALID_SURVIVOR_CHARACTER;
		}
	}
	else
	{
		// Add yaw to our view so we swing out to a cinematic view while healing.  We track our view
		// so if the player looks around during healing, we don't mess with his view when we finish
		// healing.
		C_BaseEntity *pTarget = GetEntityIAmPerformingActionOn();

		if ( pTarget || fabs( m_currentHealViewYaw ) > 0.5f )
		{
			bool isHealing = pTarget != NULL;
			bool isHealingOther = pTarget && pTarget != this && GetCurrentUseAction() != USE_ACTION_TIMED_BUTTON;
			float targetOffset = (isHealingOther) ? -90.0f : 0.0f;

			float yawDelta = targetOffset - m_currentHealViewYaw;
			if ( fabs( yawDelta ) > 0.5f )
			{
				float HealViewSpeed = ( (isHealing) ? 90.0f : 180.0f ) / HealViewChangeDuration.GetFloat();
				float maxTravelDelta = gpGlobals->frametime * HealViewSpeed;
				yawDelta = clamp( yawDelta, -maxTravelDelta, maxTravelDelta );
			}

			m_currentHealViewYaw += yawDelta;
			if ( isHealing )
			{
				pCmd->viewangles[YAW] = AngleNormalize( pCmd->viewangles[YAW] + yawDelta );
				engine->SetViewAngles( pCmd->viewangles );
			}
			else if ( m_canResetHealAngles )
			{
				pCmd->viewangles[YAW] = AngleNormalize( pCmd->viewangles[YAW] + yawDelta );
				engine->SetViewAngles( pCmd->viewangles );
			}

			if ( isHealing && fabs( m_currentHealViewYaw - targetOffset ) < 0.5f )
			{
				// If we've finished driving our angles to the Heal Other yaw, save our angles for later
				if ( !m_hasSavedHealAngles )
				{
					m_savedHealAngles = pCmd->viewangles;
					m_hasSavedHealAngles = true;
					m_canResetHealAngles = true;
				}
				else
				{
					// we've reached Heal Other angles, so see if the player has looked around.  If so, prevent
					// us from unwinding back to a bad place.
					float pitchDelta = fabs( AngleNormalize( pCmd->viewangles[PITCH] - m_savedHealAngles[PITCH] ) );
					float yawDelta = fabs( AngleNormalize( pCmd->viewangles[YAW] - m_savedHealAngles[YAW] ) );
					if ( m_canResetHealAngles && (pitchDelta > 10.0f || yawDelta > 10.0f) )
					{
						m_canResetHealAngles = false;
					}
				}
			}
		}
		else
		{
			m_hasSavedHealAngles = false;
		}

		/*
		// Move the view between players being healed so we can be cinematic and players are clear on who is being healed
		Vector targetOffset( vec3_origin );
		if ( pTarget && pTarget != this )
		{
			// center view between the players
			targetOffset = ( pTarget->WorldSpaceCenter() - WorldSpaceCenter() ) * 0.5f;
			targetOffset.z -= 10.0f; // move the view down a bit to center the players vertically
		}

		Vector delta = targetOffset - m_currentHealViewOffset;
		if ( !delta.IsZero() )
		{
			float distance = delta.NormalizeInPlace();

			float maxDistance = gpGlobals->frametime * HealViewOffsetSpeed.GetFloat();
			distance = clamp( distance, 0, maxDistance );

			m_currentHealViewOffset = m_currentHealViewOffset + delta * distance;
		}
		else
		{
			m_currentHealViewOffset = targetOffset;
		}

		eyeOrigin = eyeOrigin + m_currentHealViewOffset;
		*/

		Vector lookLocation = vec3_origin;
		bool restrictView = false;
		float maxAngle = 30.0f;

		CTongue *tongue = IsA( ZOMBIE_SMOKER ) ? dynamic_cast< CTongue * >(GetCustomAbility()) : NULL;
		if ( tongue && tongue->IsTongueActive() )
		{
			// We are forced to look at our victim as we reel them in.
			// We clamp to nn degrees instead of looking directly at them, because interpolation makes their client position untrustworthy.
			lookLocation = vec3_origin;
			if ( GetTongueVictim() )
				lookLocation = GetTongueVictim()->EyePosition();
			else
				lookLocation = tongue->GetForcedLookLocation();// tongue in flight

			restrictView = !lookLocation.IsZero();
		}

		if ( restrictView && IsAlive() && (lookLocation != vec3_origin) && (lookLocation != EyePosition()) )
		{
			QAngle eyeAngles;
			engine->GetViewAngles( eyeAngles );// Where we are actually looking
			Vector eyeForward;
			AngleVectors( eyeAngles, &eyeForward );

			Vector victimDir = lookLocation - EyePosition();
			victimDir.NormalizeInPlace();
			QAngle victimAngles;
			VectorAngles( victimDir, victimAngles );// The direction we are bound to

			float dot = victimDir.Dot( eyeForward );
			if ( dot < cosf( maxAngle * M_PI / 180.0f ) )
			{
				QAngle angleDiff = eyeAngles - victimAngles;// Find the difference
				angleDiff[PITCH] = AngleNormalize( angleDiff[PITCH] );		
				angleDiff[PITCH] = clamp( angleDiff[PITCH], -maxAngle, maxAngle );
				angleDiff[ROLL] = 0;

				pCmd->viewangles = victimAngles + angleDiff;
			}
		}

		AvoidPlayers( pCmd );
	}

	if ( IsJockeyAttacker() )
	{
		// Transform by the view angle so farwardmove and sidemove are basically worldspace desired moves

		QAngle viewAngle;
		engine->GetViewAngles( viewAngle );

		float sinYaw = sin( DEG2RAD( viewAngle[YAW] ) );
		float cosYaw = cos( DEG2RAD( viewAngle[YAW] ) );

		float jockeyForward = cosYaw * pCmd->forwardmove + sinYaw * pCmd->sidemove;
		float jockeySide = cosYaw * -pCmd->sidemove + sinYaw * pCmd->forwardmove;

		//Msg(" viewangle: %2.2f, fm, sm: %2.2f %2.2f, forward, side: %2.2f %2.2f\n", viewAngle[YAW], pCmd->forwardmove, pCmd->sidemove, jockeyForward, jockeySide );

		pCmd->forwardmove = jockeyForward;
		pCmd->sidemove = jockeySide;
	}

	if ( TerrorGameRules()->IsInIntro() && IsOnASurvivorTeam() )
	{
		pCmd->viewangles = vec3_angle;
	}

	// no strafing with left thumbstick on ladders (makes you fly off too easily)
	if ( ( GetMoveType() == MOVETYPE_LADDER && !enginevgui->IsGameUIVisible() ) &&
		 ( IsX360() || in_joystick.GetInt() ) )
	{
		pCmd->sidemove = 0;
		pCmd->buttons &= ~( IN_MOVELEFT | IN_MOVERIGHT );
	}

	return ret;
}

//--------------------------------------------------------------------------------------------------------
Vector CalcLeanViewOffset( const Vector &origin, const QAngle &angles, float zOffset, bool isPounceVictim );


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcInEyeCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	BaseClass::CalcInEyeCamView( eyeOrigin, eyeAngles, fov );

	C_TerrorPlayer *observerTarget = ToTerrorPlayer( GetObserverTarget() );
	if ( observerTarget )
	{
		if ( observerTarget->IsAlive() && observerTarget->IsIncapacitated() )
		{
			// Target's roll from being incap'd only gets communicated when he shoots (and therefore uses the punch 
			// where that roll is stored).  So we'll do it here, and it will be right even when shooting.
			engine->GetViewAngles( eyeAngles );
			eyeAngles.z = SurvivorIncapRoll.GetFloat();
			engine->SetViewAngles( eyeAngles );
		}
		else
		{
			// Otherwise, we have no roll.
			ResetViewAngleRoll( eyeAngles );
		}

		if ( observerTarget->IsAlive() )
		{
			if ( m_observerViewOffsetPlayer != observerTarget )
			{
				m_observerViewOffsetPlayer = observerTarget;
				m_observerViewOffset = m_vecViewOffset.z;
			}

			if ( m_observerViewOffset < m_vecViewOffset.z )
			{
				m_observerViewOffset += gpGlobals->frametime*96.0f;
				m_observerViewOffset = clamp( m_observerViewOffset, m_observerViewOffset, m_vecViewOffset.z );
			}
			else if ( m_observerViewOffset > m_vecViewOffset.z )
			{
				m_observerViewOffset -= gpGlobals->frametime*48.0f;
				m_observerViewOffset = clamp( m_observerViewOffset, m_vecViewOffset.z, m_observerViewOffset );
			}

			// Now replicate the "lean forward/back" behavior
			if ( observerTarget->IsUsingMountedWeapon() )
			{
				// take the default view
			}
			else
			{
				eyeOrigin = observerTarget->GetAbsOrigin() + CalcLeanViewOffset( observerTarget->GetAbsOrigin(), eyeAngles, m_observerViewOffset, observerTarget->IsPounceVictim() );
			}

			// HAX - when splitscreen spectating, just slam the eye origin
			if ( IsSplitScreenPartner( observerTarget ) )
			{
				eyeOrigin = observerTarget->EyePosition();
			}

			observerTarget->CalcViewModifications( eyeOrigin, eyeAngles );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OverrideMouseInput( float * RESTRICT x, float * RESTRICT y ) RESTRICT
{
	BaseClass::OverrideMouseInput( x, y );

	if ( *x != m_lastMouseX || *y != m_lastMouseY )
	{
		m_lastMouseX = *x;
		m_lastMouseY = *y;
		m_lastMouseMovementTime = gpGlobals->curtime;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OverrideJoystickInput( float * RESTRICT pitch, float * RESTRICT yaw ) RESTRICT
{
	BaseClass::OverrideJoystickInput( pitch, yaw );

	if ( !CloseEnough( *pitch, 0.f ) || !CloseEnough( *yaw, 0.f ) )
	{
		m_lastMouseMovementTime = gpGlobals->curtime;
	}
}


//--------------------------------------------------------------------------------------------------------
void QAngleNormalize( QAngle &angles )
{
	angles[0] = AngleNormalize( angles[0] );
	angles[1] = AngleNormalize( angles[1] );
	angles[2] = AngleNormalize( angles[2] );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcChaseCamView(Vector& eyeOrigin, QAngle& eyeAngles, float& fov)
{
	m_observerViewOffsetPlayer = NULL;
	m_currentViewDistance = 0.0f;

	if ( spec_lockedchasecam.GetBool() && m_lastMouseMovementTime + spec_lockedchasecam_delay.GetFloat() < gpGlobals->curtime )
	{
		C_TerrorPlayer *target = ToTerrorPlayer( GetObserverTarget() );
		if ( target )
		{
			Vector forward;
			target->EyeVectors( &forward );

			VectorAngles( forward, eyeAngles );
			eyeAngles[YAW] = AngleNormalize( eyeAngles[YAW] + spec_lockedchasecam_yaw.GetFloat() );
			eyeAngles[PITCH] = AngleNormalize( eyeAngles[PITCH] + spec_lockedchasecam_pitch.GetFloat() );

			QAngle oldEyeAngles;
			engine->GetViewAngles( oldEyeAngles );

			QAngle eyeAngleDiff( eyeAngles - oldEyeAngles );
			QAngleNormalize( eyeAngleDiff );

			QAngle newEyeAngles = oldEyeAngles + eyeAngleDiff * spec_lockedchasecam_center_speed.GetFloat() * gpGlobals->frametime;
			QAngleNormalize( newEyeAngles );

			if ( m_lastMouseMovementTime + spec_lockedchasecam_delay.GetFloat() < gpGlobals->curtime )
			{
				engine->SetViewAngles( newEyeAngles );
			}
		}
	}
	BaseClass::CalcChaseCamView( eyeOrigin, eyeAngles, fov );

	// Clear roll, in case we were watching someone rolled a moment before.
	ResetViewAngleRoll( eyeAngles );
}


//--------------------------------------------------------------------------------------------------------
Vector C_TerrorPlayer::GetChaseCamViewOffset( CBaseEntity *target )
{
	C_TerrorPlayer *player = ToTerrorPlayer( target );
	if ( player )
	{
		// if we're far out, aim at mid-chest. as we get close, aim at head (forward attachment)
		Vector mins, maxs;
		target->GetRenderBounds( mins, maxs );

		Vector chest, head;

		chest.x = target->GetAbsOrigin().x;
		chest.y = target->GetAbsOrigin().y;
		chest.z = target->GetAbsOrigin().z + 0.7f * ( maxs.z - mins.z );

		// if we're far out, aim at mid-chest. as we get close, aim at head (forward attachment)
		C_BaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing GetAttachment
		QAngle angles;
		if ( player->GetAttachment( "forward", head, angles ) && spec_cinematic.GetBool() )
		{
			// Don't move the target around in the XY plane - it causes jittering
			head.x = target->GetAbsOrigin().x;
			head.y = target->GetAbsOrigin().y;
		}
		else
		{
			head = target->GetAbsOrigin();
			head.z += target->GetViewOffset().z;

			if ( ( player->IsOnASurvivorTeam() && ( player->GetCharacter() == SURVIVOR_COACH || player->GetCharacter() == SURVIVOR_BIKER ) ) ||
				 player->IsA( ZOMBIE_TANK ) )
			{
				head.z += 5.0f;
			}
		}
		C_BaseEntity::PopEnableAbsRecomputations();

		float range = spec_chasedistance.GetFloat();	// need to use something that doesn't change here, or we'll jitter

		Vector lookat;

		if ( player->IsUsingMountedWeapon() )
		{
			lookat = head;
		}
		else if ( range < SpecCloseUpRange.GetFloat() )
		{
			// close up - frame face
			lookat = head;
		}
		else 
		{
			if ( range > SpecLongShotRange.GetFloat() )
			{
				// long shot - frame whole body
				lookat = chest;
			}
			else
			{
				// transition between
				float t = ( range - SpecCloseUpRange.GetFloat() ) / ( SpecLongShotRange.GetFloat() - SpecCloseUpRange.GetFloat() );

				// use cosine to smooth out the transition
				t = 1.0f - cos( 1.57f * t );

				lookat = head + t * ( chest - head );
			}
		}

		return lookat - player->GetObserverCamOrigin();
	}

	return VEC_VIEW;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcRoamingView(Vector& eyeOrigin, QAngle& eyeAngles, float& fov)
{
	m_observerViewOffsetPlayer = NULL;
	m_currentViewDistance = 0.0f;

	// do not invoke base class here
	// BaseClass::CalcRoamingView( eyeOrigin, eyeAngles, fov );

	// animate camera fly-throughs
	if ( IsFlying )
	{
		if ( FlyKeyframeVector.Count() == 0 )
		{
			// no keys
			DevMsg( "Can't fly - no keyframes\n" );
			IsFlying = false;
			return;
		}

		if ( FlyIndex < 0 )
		{
			// start at first key
			eyeOrigin = FlyKeyframeVector[0].m_pos;
			eyeAngles = FlyKeyframeVector[0].m_angles;
			FlyCamera = FlyKeyframeVector[0];
			FlyIndex = 0;
			FlyInterp = 0.0f;
		}
		else
		{
			// interpolate between keys
			Vector delta = FlyKeyframeVector[ FlyIndex+1 ].m_pos - FlyKeyframeVector[ FlyIndex ].m_pos;
			float length = delta.Length();

			const float deltaT = 0.01f;
			float step = FlySpeed.GetFloat() * deltaT;

			FlyInterp += step / length;

			if ( FlyIndex > 0 )
			{
				Hermite_Spline( FlyKeyframeVector[ FlyIndex-1 ].m_pos, FlyKeyframeVector[ FlyIndex ].m_pos, FlyKeyframeVector[ FlyIndex+1 ].m_pos, FlyInterp, eyeOrigin );

				Quaternion q1( RadianEuler( FlyKeyframeVector[ FlyIndex-1 ].m_angles ) );
				Quaternion q2( RadianEuler( FlyKeyframeVector[ FlyIndex ].m_angles ) );
				Quaternion q3( RadianEuler( FlyKeyframeVector[ FlyIndex+1 ].m_angles ) );
				Quaternion qOut;
				Hermite_Spline( q1, q2, q3, FlyInterp, qOut );

				QuaternionAngles( qOut, eyeAngles );
			}
			else
			{
				eyeOrigin = FlyKeyframeVector[ FlyIndex ].m_pos + FlyInterp * delta;

				Quaternion q1( RadianEuler( FlyKeyframeVector[ FlyIndex ].m_angles ) );
				Quaternion q2( RadianEuler( FlyKeyframeVector[ FlyIndex+1 ].m_angles ) );
				Quaternion qOut;
				//QuaternionSlerp( q1, q2, FlyInterp, qOut );
				QuaternionBlend( q1, q2, FlyInterp, qOut );

				QuaternionAngles( qOut, eyeAngles );
			}



			//NDebugOverlay::Box( eyeOrigin, Vector( -1, -1, -1 ), Vector( 1,1,1 ), 255, 255, 0, 255, 99999.9f );

			if ( FlyInterp > 1.0f )
			{
				++FlyIndex;

				if ( FlyIndex >= FlyKeyframeVector.Count()-1 )
				{
					// reached end
					IsFlying = false;
					return;
				}

				float remainder = ( FlyInterp - 1.0f ) * length;

				length = ( FlyKeyframeVector[ FlyIndex+1 ].m_pos - FlyKeyframeVector[ FlyIndex ].m_pos ).Length();

				FlyInterp = remainder / length;
			}
		}
		return;
	}


	eyeOrigin = EyePosition();

	C_BaseEntity *target = GetObserverTarget();

	if ( target && spec_cinematic.GetBool() )
	{
		// aim view towards observer target
		Vector lookat = target->GetObserverCamOrigin() + GetChaseCamViewOffset( target );

		Vector error = lookat - m_observerTargetPosition;
		float errorLength = error.NormalizeInPlace();

		if ( errorLength > SpecMaxTrackingError.GetFloat() )
		{
			// target must have changed - snap to it
			m_observerTargetPosition = lookat;
		}
		else
		{
			// move towards desired lookat point
			m_observerTargetPosition += error * errorLength * SpecTrackingPower.GetFloat() * gpGlobals->frametime;
		}

		Vector to = m_observerTargetPosition - eyeOrigin;

		VectorAngles( to, eyeAngles );
		engine->SetViewAngles( eyeAngles );
	}
	else
	{
		eyeAngles = EyeAngles();
	}

	fov = GetFOV();

	// Clear roll, in case we were watching someone rolled a moment before.
	ResetViewAngleRoll( eyeAngles );
}

//--------------------------------------------------------------------------------------------------------
// Sets the current view angle roll to zero in the engine.  Fills in eyeAngles with engine view angles
// after resetting roll.
void C_TerrorPlayer::ResetViewAngleRoll( QAngle &eyeAngles )
{
	engine->GetViewAngles( eyeAngles );
	eyeAngles.z = 0.0f;
	engine->SetViewAngles( eyeAngles );
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcDeathCamView(Vector& eyeOrigin, QAngle& eyeAngles, float& fov)
{
	m_observerViewOffsetPlayer = NULL;
	m_currentViewDistance = 0.0f;

	BaseClass::CalcDeathCamView( eyeOrigin, eyeAngles, fov );

	// Clear roll, in case we were watching someone rolled a moment before.
	ResetViewAngleRoll( eyeAngles );
}


// Quakeworld bob code, this fixes jitters in the multiplayer since the clock (gpGlobals->curtime) isn't quite linear
// Lifted from Condition Zero, split into walk/run/duck values
ConVar cl_viewbob_cyclerate_run( "cl_viewbob_cyclerate_run", "0.4", FCVAR_NONE, "Speed of view bob while running" );
ConVar cl_viewbob_cyclerate_walk( "cl_viewbob_cyclerate_walk", "0.8", FCVAR_NONE, "Speed of view bob while walking" );
ConVar cl_viewbob_cyclerate_duck( "cl_viewbob_cyclerate_duck", "0.6", FCVAR_NONE, "Speed of view bob while ducked" );
ConVar cl_viewbob_up( "cl_viewbob_up", "0.5", FCVAR_NONE, "Percent of view bob that is above the eye pos" );
ConVar cl_viewbob_scale( "cl_viewbob_scale", "0.01", FCVAR_NONE, "Size of view bob" );
ConVar cl_viewbob_scale_duck( "cl_viewbob_scale_duck", "0.02", FCVAR_NONE, "Size of view bob while ducked" );
ConVar cl_viewbob( "cl_viewbob", "1", FCVAR_NONE, "enables view bob" );	// FCVAR_ARCHIVE?
void C_TerrorPlayer::CalcViewBob( Vector &eyeOrigin, float &fov )
{
	if ( !cl_viewbob.GetBool() )
		return;

	float	cycle;
	Vector	vel;

	C_TerrorPlayer *target = NULL;
	if ( GetObserverMode() == OBS_MODE_IN_EYE )
	{
		target = ToTerrorPlayer( GetObserverTarget() );
	}
	if ( !target )
	{
		target = this;
	}

	if ( target->GetBobUpdateFrame() != gpGlobals->framecount )
	{
		target->SetViewBobTotalTime( target->GetViewBobTotalTime() + gpGlobals->frametime );
		target->SetBobUpdateFrame( gpGlobals->framecount );
	}

	if ( target->GetGroundEntity() == NULL || gpGlobals->curtime == m_viewBobLastTime || gpGlobals->frametime <= 0.0f || target->IsUsingMountedWeapon() )
	{
		// just use old value
		eyeOrigin.z += m_viewBob;
		return;
	}
	m_viewBobLastTime = gpGlobals->curtime;

	// bob is proportional to simulated velocity in the xy plane
	// (don't count Z, or jumping messes it up)
	target->EstimateAbsVelocity( vel );
	vel[2] = 0;

	float bobcycle = cl_viewbob_cyclerate_walk.GetFloat();
	float scale = cl_viewbob_scale.GetFloat();
	if ( IsDucked() )
	{
		bobcycle = cl_viewbob_cyclerate_duck.GetFloat();
		scale = cl_viewbob_scale_duck.GetFloat();
	}
	else if ( m_nButtons & IN_SPEED )
	{
		bobcycle = cl_viewbob_cyclerate_walk.GetFloat();
	}
	else
	{
		bobcycle = cl_viewbob_cyclerate_run.GetFloat();
	}

	cycle = target->GetViewBobTotalTime() - (int)( target->GetViewBobTotalTime() / bobcycle ) * bobcycle;
	cycle /= bobcycle;

	if ( cycle < cl_viewbob_up.GetFloat() )
	{
		cycle = M_PI * cycle / cl_viewbob_up.GetFloat();
	}
	else
	{
		cycle = M_PI + M_PI * ( cycle - cl_viewbob_up.GetFloat() )/( 1.0 - cl_viewbob_up.GetFloat() );
	}

	m_viewBob = sqrt( vel[0] * vel[0] + vel[1] * vel[1] ) * scale;
	m_viewBob = m_viewBob * 0.3 + m_viewBob * 0.7 * sin(cycle);
	m_viewBob = MIN( m_viewBob, 4 );
	m_viewBob = MAX( m_viewBob, -7 );
	eyeOrigin.z += m_viewBob;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSpeechVOIP( bool bVoice )
{
	// FIXME: Only show if they are on the same team?
	if ( bVoice )
	{
		if ( !m_speechVOIPParticleEffect.IsValid() )
		{
			MDLCACHE_CRITICAL_SECTION();
			DispatchParticleEffect( SPEECH_VIOP_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, "forward" );
		}
	}
	else
	{
		if ( m_speechVOIPParticleEffect.IsValid() )
		{
			m_speechVOIPParticleEffect->StopEmission();
			ParticleProp()->StopParticlesNamed( SPEECH_VIOP_PARTICLE_EFFECT_NAME, true );
			m_speechVOIPParticleEffect = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov )
{
	if ( IsAlive() || GetObserverMode() != OBS_MODE_IN_EYE )
	{
		Vector viewOffset = UpdateViewOffset( GetAbsOrigin(), eyeAngles );
		viewOffset.z = GetViewOffset().z; // only need to smooth xy plane
		C_BaseEntity::SetViewOffset( viewOffset ); // don't reset network timestamp
	}
	else
	{
		// in-eye
		C_TerrorPlayer *target = ToTerrorPlayer( GetObserverTarget() );
		if ( target )
		{
			Vector viewOffset = target->UpdateViewOffset( target->GetAbsOrigin(), eyeAngles );
			C_BaseEntity::SetViewOffset( viewOffset ); // don't reset network timestamp
		}
	}

	BaseClass::CalcView( eyeOrigin, eyeAngles, zNear, zFar, fov );

	if ( IsAlive() || GetObserverMode() == OBS_MODE_IN_EYE )
	{
		CalcViewBob( eyeOrigin, fov );
	}

	if ( IsAlive() )
	{
		m_observerViewOffsetPlayer = NULL;

		if ( !::input->CAM_IsThirdPerson() )
		{
			CalcViewModifications( eyeOrigin, eyeAngles );
		}
	}

	Vector forward;

	// Allow swinging the view in and out like in 3rd person spec
	AngleVectors( eyeAngles, &forward );
	forward.NormalizeInPlace();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CalcViewModifications( Vector &eyeOrigin, QAngle &eyeAngles )
{

	Vector forward;

	// Allow swinging the view in and out like in 3rd person spec
	AngleVectors( eyeAngles, &forward );
	forward.NormalizeInPlace();
	float idealOffset = GetIdealViewDistance();
	float zoomInSpeed = 58.0f;
	float zoomOutSpeed = 256.0f;
	if ( IsA( ZOMBIE_TANK ) )
	{
		if ( IsIncapacitated() || IsMotionControlledXY( GetMainActivity() ) || IsExternalViewDesired( GetMainActivity() ) )
		{
			// Bigger, so zoom back faster
			zoomOutSpeed = 512.0f;
		}
	}
	else if ( IsPerformingActionOnSomeoneElse() || !m_currentHealViewOffset.IsZero() || IsDraggingFromTongueParalyzed() )
	{
		zoomInSpeed = 512.0f;
		zoomOutSpeed = 512.0f;
	}
	else if ( IsJockeyAttacker() || IsJockeyVictim() )
	{
		zoomOutSpeed = 512.0f;
	}
	else if ( IsCarryVictim()  )
	{
		zoomOutSpeed = 1024.0f;
	}

	if ( m_currentViewDistance < idealOffset )
	{
		m_currentViewDistance += gpGlobals->frametime*zoomOutSpeed;
		m_currentViewDistance = clamp( m_currentViewDistance, m_currentViewDistance, idealOffset );
	}
	else if ( m_currentViewDistance > idealOffset )
	{
		m_currentViewDistance -= gpGlobals->frametime*zoomInSpeed;
		m_currentViewDistance = clamp( m_currentViewDistance, idealOffset, m_currentViewDistance );
	}
	forward *= m_currentViewDistance;

	// Move the view between players being healed so we can be cinematic and players are clear on who is being healed
	Vector targetOffset( vec3_origin );
	if ( IsPerformingActionOnSomeoneElse() )
	{
		C_BaseEntity *pActionTarget = GetEntityIAmPerformingActionOn();
		if ( pActionTarget )
		{
			// center view between the players
			Vector vecTarget = ( pActionTarget->IsPlayer() ) ? pActionTarget->WorldSpaceCenter() : pActionTarget->GetAbsOrigin();
			targetOffset = ( vecTarget - WorldSpaceCenter() ) * 0.5f;
			targetOffset.z -= 10.0f; // move the view down a bit to center the players vertically
		}
	}

	// we need to go a little higher if this is a 3rd-person tank, we don't want him in the way of our view.
	if ( IsA( ZOMBIE_TANK ) && m_currentViewDistance != 0.0f )
	{
		targetOffset.z += 24.0f;
	}

	Vector delta = targetOffset - m_currentHealViewOffset;
	if ( !delta.IsZero() )
	{
		float distance = delta.NormalizeInPlace();

		float HealViewSpeed = 50.0f / HealViewChangeDuration.GetFloat();
		if ( targetOffset.IsZero() )
		{
			HealViewSpeed *= 2.0f;
		}
		float maxDistance = gpGlobals->frametime * HealViewSpeed;
		distance = clamp( distance, 0, maxDistance );

		m_currentHealViewOffset = m_currentHealViewOffset + delta * distance;
	}
	else
	{
		m_currentHealViewOffset = targetOffset;
	}

	eyeOrigin = eyeOrigin + m_currentHealViewOffset;

	if ( IsJockeyAttacker() )
	{
		eyeOrigin = GetJockeyVictim()->WorldSpaceCenter();
	}
	else if ( IsJockeyVictim() && ( gpGlobals->curtime > m_fJockeyAttachTime ) )
	{
		eyeOrigin = WorldSpaceCenter();
	}

	if ( IsCarryVictim() )
	{
		eyeOrigin += GetCarryAttacker()->GetAbsVelocity() * 0.1f;
	}

	if ( m_currentViewDistance != 0.0f )
	{
		trace_t trace;
		C_BaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
		CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
		static Vector WALL_MIN(-7,-7,-7);
		static Vector WALL_MAX(7,7,7);
		UTIL_TraceHull( eyeOrigin, eyeOrigin + forward, WALL_MIN, WALL_MAX, MASK_SOLID, &filter, &trace );
		C_BaseEntity::PopEnableAbsRecomputations();

		if (trace.fraction < 1.0)
		{
			m_currentViewDistance = MIN( -0.1, -VectorLength(trace.endpos - eyeOrigin) );
		}

		eyeOrigin = trace.endpos;
	}
}


//--------------------------------------------------------------------------------------------------------
// does low-violence translations of sequences from the server
int C_TerrorPlayer::GetValidSequence( int networkSequence ) const
{
	if ( !UTIL_IsLowViolence() )
	{
		return networkSequence;
	}

	int index = m_lowViolenceSequenceMap.Find( networkSequence );
	if ( index != m_lowViolenceSequenceMap.InvalidIndex() )
	{
		return m_lowViolenceSequenceMap[index];
	}

	return networkSequence;
}

//--------------------------------------------------------------------------------------------------------
// Purpose: Don't add layers if they are behind us.
//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::AccumulateLayers( IBoneSetup &boneSetup, Vector pos[], Quaternion q[], float currentTime )
{
	if ( !IsBehindLocalPlayer() )
	{
		BaseClass::AccumulateLayers( boneSetup, pos, q, currentTime );
	}
}

//--------------------------------------------------------------------------------------------------------
// Purpose: Clear transitions when "they" are behind us.
//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::MaintainSequenceTransitions( IBoneSetup &boneSetup, float flCycle, Vector pos[], Quaternion q[] )
{
	if ( IsBehindLocalPlayer() )
	{
		m_SequenceTransitioner.RemoveAll();
	}

	BaseClass::MaintainSequenceTransitions( boneSetup, flCycle, pos, q );
}

//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_TerrorPlayer::OnNewModel( void )
{
	int sequence = GetSequence();

	CStudioHdr *hdr = BaseClass::OnNewModel();
	m_lowViolenceSequenceMap.RemoveAll();
	if( hdr )
	{
		for ( int i=0; i < hdr->GetNumSeq(); ++i )
		{
			Activity act = GetSequenceActivity( i );
			int replacementSequence = -1;
			switch ( act )
			{
			case ACT_TERROR_INCAP_FROM_TONGUE:
				replacementSequence = SelectWeightedSequence( ACT_TERROR_INCAP_FROM_TONGUE_GERMANY );
				if ( replacementSequence >= 0 )
				{
					m_lowViolenceSequenceMap.Insert( i, replacementSequence );
				}
				break;
			case ACT_TERROR_HANGING_FROM_TONGUE:
				replacementSequence = SelectWeightedSequence( ACT_TERROR_HANGING_FROM_TONGUE_GERMANY );
				if ( replacementSequence >= 0 )
				{
					m_lowViolenceSequenceMap.Insert( i, replacementSequence );
				}
				break;
			case ACT_TERROR_IDLE_FALL_FROM_TONGUE:
				replacementSequence = SelectWeightedSequence( ACT_TERROR_IDLE_FALL_FROM_TONGUE_GERMANY );
				if ( replacementSequence >= 0 )
				{
					m_lowViolenceSequenceMap.Insert( i, replacementSequence );
				}
				break;
			case ACT_TERROR_STANDING_CHOKE_FROM_TONGUE:
				replacementSequence = SelectWeightedSequence( ACT_TERROR_STANDING_CHOKE_FROM_TONGUE_GERMANY );
				if ( replacementSequence >= 0 )
				{
					m_lowViolenceSequenceMap.Insert( i, replacementSequence );
				}
				break;
			}
		}
	}

	// cache flex controller index for facial expression animation
	m_angryFlexController[0] = FindFlexController( "angry1" );
	m_angryFlexController[1] = FindFlexController( "angry2" );
	m_angryFlexController[2] = FindFlexController( "angry3" );

	m_fearFlexController[0] = FindFlexController( "fear1" );
	m_fearFlexController[1] = FindFlexController( "fear2" );
	m_fearFlexController[2] = FindFlexController( "fear3" );

	m_deadFlexController = FindFlexController( "dead" );

	m_eyeUpDownFlexController = FindFlexController( "eyes_updown" );
	m_eyeRightLeftFlexController = FindFlexController( "eyes_rightleft" );
	m_eyeSaccadeTimer.Invalidate();
	m_eyeSaccadeYaw = 0.0f;
	m_eyeSaccadePitch = 0.0f;

	m_mouthFlexController = FindFlexController( "presser" );

	// Reset flex controllers
	m_iv_flexWeight.Reset();
	for ( int i=0; i<GetNumFlexControllers(); ++i )
	{
		SetFlexWeight( (LocalFlexController_t)i, 0 );
	}

	// Server is controlling our sequence, so don't blow away what might be a valid
	// sequence for the new model...
	if ( hdr && sequence < hdr->GetNumSeq() )
	{
		ResetSequence( sequence );
	}


	// Fix for the player model being illuminated by the flashlight:
	// RecvProxy_PlayerSequence adds the entity to the client leaf system before it has a model assigned.
	// When a model changes, re-add it to the leaf system.
	RemoveFromLeafSystem();
	AddToLeafSystem();

	return hdr;
}


void C_TerrorPlayer::CachePoseParameters( void ) 
{
	BaseClass::CachePoseParameters();
	m_iPoseParamDismount = LookupPoseParameter( "dismount" );
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateClientSideAnimation( void )
{
	VPROF( "C_TerrorPlayer::UpdateClientSideAnimation" );

	if ( GetTeamNumber() < FIRST_GAME_TEAM )
		return;

	if ( NextBotStop.GetBool() || (GetFlags() & FL_NEXTBOT_FROZEN) != 0 )
	{
		return;
	}

	// Create the player planes to test back-sidedness against.
	TestBehindLocalPlayer(); 

	// We do this in a different order than the base class.
	// We need our cycle to be valid for when we call the playeranimstate update code, 
	// or else it'll synchronize the upper body anims with the wrong cycle.
	if ( GetSequence() != -1 )
	{
		// move frame forward
		FrameAdvance( 0.0f ); // 0 means to use the time we last advanced instead of a constant
	}

	// Turn eyes/head towards our vocalization target, if any.  Only within tolerance, though.
	C_TerrorPlayer *targetPlayer = NULL;// TODO: enable post-QuakeCon GetVocalizationTarget();
	float targetAmount = 1.0f;
	bool turnHead = true;
	if ( targetPlayer )
	{
		// fade in/out
		const float LookAtFadeInTime = 0.5f;
		const float LookAtFadeOutTime = 0.5f;

		float elapsed = m_vocalizationSubjectTimer.GetElapsedTime();
		float duration = m_vocalizationSubjectTimer.GetCountdownDuration();
		float remaining = duration - elapsed;

		if ( elapsed < LookAtFadeInTime )
		{
			targetAmount = sinf( elapsed/LookAtFadeInTime * M_PI_F * 0.5f );
		}
		else if ( remaining < LookAtFadeOutTime )
		{
			targetAmount = sinf( remaining/LookAtFadeOutTime * M_PI_F * 0.5f );
		}
	}

	if ( LookAtPlayer.GetInt() > 0 )
	{
		targetPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( LookAtPlayer.GetInt() ) );
		targetAmount = 1.0f;
		turnHead = false;
	}

	Vector forward;
	Vector targetForward;
	EyeVectors( &forward );
	if ( targetPlayer )
	{
		const float VocalizeLookAtDotTolerance = 0.8f;
		Vector targetEyes = targetPlayer->EyePosition();
		targetForward = targetEyes - EyePosition();
		targetForward.NormalizeInPlace();

		if ( targetForward.Dot( forward ) < VocalizeLookAtDotTolerance && turnHead )
		{
			targetPlayer = NULL;
		}
	}

	QAngle viewAngles;
	if ( C_BasePlayer::IsLocalPlayer( this ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( this );
		viewAngles = EyeAngles();
	}
	else
	{
		viewAngles = GetNetworkedEyeAngles();
	}

	// Now blend in the head turn
	if ( targetPlayer && turnHead )
	{
		QAngle targetAngles;
		VectorAngles( targetForward, targetAngles );

		//float actual = AngleNormalizePositive( viewAngles[YAW] );

		for ( int i=0; i<3; ++i )
		{
			targetAngles[i] = AngleNormalizePositive( targetAngles[i] );
			viewAngles[i] = AngleNormalizePositive( AngleNormalizePositive( viewAngles[i] * (1.0f - targetAmount) ) + AngleNormalizePositive( targetAngles[i] * targetAmount ) );
		}

		/*
		if ( targetAmount < 1.0f )
		{
			DevMsg( "%f%%, %f -> %f, is %f\n",
				targetAmount,
				actual, targetAngles[YAW], viewAngles[YAW] );
		}
		*/
	}

	// Orient eyes
	if ( targetPlayer )
	{
		m_viewtarget = targetPlayer->EyePosition();
		m_viewtarget.z += LookAtOffset.GetFloat();
	}
	else if (m_lookatPlayer)
	{
		// This is the actual code that forces the player to look at another players eyes.  The rest of the code
		// in this member function is client debug test code.

		// by default, look at the eye position
		m_viewtarget = m_lookatPlayer->EyePosition();
		if (IsLocalPlayer( m_lookatPlayer ))
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( m_lookatPlayer );
			C_BasePlayer *pPlayer = ToBasePlayer(m_lookatPlayer);
			if (pPlayer && !pPlayer->IsObserver())
			{
				// if it's an active player, look at the camera
				m_viewtarget = MainViewOrigin( pPlayer->GetSplitScreenPlayerSlot() );
			}
		}
	}
	else if ( m_lookAtEntity && !m_lookAtTimer.IsElapsed() )
	{

		// by default, look at the eye position
		m_viewtarget = m_lookAtEntity->EyePosition();
		if (IsLocalPlayer( m_lookAtEntity ))
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( m_lookAtEntity );
			C_BasePlayer *pPlayer = ToBasePlayer(m_lookAtEntity);
			if (pPlayer && !pPlayer->IsObserver())
			{
				// if it's an active player, look at the camera
				m_viewtarget = MainViewOrigin( pPlayer->GetSplitScreenPlayerSlot() );
			}
		}
	}
	else
	{
		// view target isn't networked, so make it from the players v_angle and a fixed distance away
		m_viewtarget = EyePosition() + 1000.0f * forward;
	}

	// DevMsgRT( "%.3f : client  %d : %.1f %.1f %.1f\n", gpGlobals->curtime, entindex(), m_viewtarget.x, m_viewtarget.y, m_viewtarget.z );

	// Update the animation data. It does the local check here so this works when using
	// a third-person camera (and we don't have valid player angles).
	m_PlayerAnimState->Update( viewAngles[YAW], viewAngles[PITCH] );

	if ( GetSequence() != -1 )
	{
		// latch old values
		OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
	}

	if ( IsOnASurvivorTeam() )
	{
		UpdateSurvivorFacialExpression();
	}
	else if ( GetTeamNumber() == TEAM_ZOMBIE )
	{
		UpdateInfectedFacialExpression();
	}

	C_TerrorWeapon *weapon = GetActiveTerrorWeapon();
	if ( weapon )
	{
		C_TerrorViewModel *pViewModel = assert_cast<C_TerrorViewModel *>( GetViewModel( weapon->m_nViewModelIndex ) );
		if ( pViewModel )
		{
			pViewModel->UpdateViewmodelAddon();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	BaseClass::DoAnimationEvent( event, nData );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( IsGhost() )
		return;

	m_PlayerAnimState->FireEvent( origin, angles, event, options );
	BaseClass::FireEvent( origin, angles, event, options );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnLadderMount( void )
{
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnLadderDismount( void )
{
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateFacialExpressionScene( const char *sceneName )
{
	if ( m_facialExpressionSceneName && sceneName && FStrEq( m_facialExpressionSceneName, sceneName ) )
	{
		return;
	}

	RemoveFacialExpressionScene();
	if ( !sceneName || !SurvivorExpressions.GetBool() )
	{
		return;
	}

	// Sometimes hit this when spawning on survivors but haven't chosen a character yet
	if ( GetCharacter() == INVALID_SURVIVOR_CHARACTER )
		return;

	const char *fullSceneName = VarArgs( "scenes/%s/%s", SurvivorCharacterName( GetCharacter() ), sceneName );
	/* TODO: IsStillAsyncLoading went away in merge
	if ( scenefilecache->IsStillAsyncLoading( fullSceneName ) )
	{
		return; // we'll add it when it's loaded
	}
	*/

	C_SceneEntity *sceneEntity = new class C_SceneEntity;
 
	if ( sceneEntity->InitializeAsClientEntity( "", false ) == false )
	{
		// we failed to initialize this entity so just return gracefully
		sceneEntity->Remove();
		return;
	}

	g_pClientLeafSystem->EnableRendering( sceneEntity->RenderHandle(), false );

	// setup the handle
	m_facialExpressionScene = sceneEntity;
	m_facialExpressionSceneName = sceneName;

	// setup the scene
	sceneEntity->SetupClientOnlyScene( fullSceneName, this, true );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::RemoveFacialExpressionScene( void )
{
	if ( m_facialExpressionScene.Get() )
	{
		// if this is a client created scene, there's no way to fade it out so just delete it
		if ( m_facialExpressionScene->IsClientOnly() )
		{
			m_facialExpressionScene->StopClientOnlyScene();
			UTIL_Remove( m_facialExpressionScene );
		}

		m_facialExpressionScene = NULL;
	}

	m_facialExpressionSceneName = NULL;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::OwnsChoreoScene( CChoreoScene *pScene ) const
{
	return m_facialExpressionScene.Get() && m_facialExpressionScene->OwnsChoreoScene( pScene );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::Precache( void )
{
	BaseClass::Precache();
}

//-----------------------------------------------------------------------------
// Purpose: The player is dead, stop/remove the players facial expression.
//-----------------------------------------------------------------------------
void C_TerrorPlayer::FacialExpressionDead( void )
{
	// Set to dead face
	RemoveFacialExpressionScene();

	if ( !SurvivorExpressions.GetBool() )
	{
		for( int i=0; i<NUM_EXPRESSION_LEVELS; ++i )
		{
			SetFlexWeight( m_angryFlexController[i], 0.0f );
			SetFlexWeight( m_fearFlexController[i], 0.0f );
		}
	}

	SetFlexWeight( m_deadFlexController, 1.0f );

	m_lastActualHealth = 0.0f;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void C_TerrorPlayer::CalculateFearAndAngerLevels( float &flFear, float &flAnger )
{
	float actualHealth = GetActualHealth();

	if ( IsHangingFromTongue() )
	{
		// full rage face from the strain
		flAnger = 1.0f;
		flFear = 0.0f;
	}
	else if ( IsHangingFromLedge() )
	{
		flAnger = 0.0f;

		flFear = 1.0f - ( GetHealth() / SurvivorLedgeGrabHealth.GetFloat() );	
		flFear += 0.33f;

		if ( flFear > 1.0f )
			flFear = 1.0f;
	}
	else if ( IsTongueVictim() || IsPounceVictim() || IsJockeyVictim() ||
		IsHangingFromLedge() || IsFallingFromLedge() || IsPummelVictim() )
	{
		flAnger = 0.0f;
		flFear = 1.0f;
	}
	else if ( IsIT() || IsIncapacitated() )
	{
		// high base level of fear, pain amplifies it
		flAnger = 0.0f;
		flFear = 0.66f;
	}
	else
	{
		flAnger = GetIntensity();
		flFear = 0.0f;

		const float hurt = 1.25f * SurvivorLimpHealth.GetFloat();

		if ( actualHealth < hurt )
		{
			// keep minimum intensity due to the pain of limping
			float intensity = clamp( GetIntensity(), 0.33f, 1.0f );

			// crossfade anger into moderate fear as health gets low
			const float fearRate = 2.0f;
			float fearFactor = fearRate * ( 1.0f - ( actualHealth / hurt ) );
			fearFactor = clamp( fearFactor, 0.0f, 1.0f );

			flFear = 0.66f * intensity * fearFactor;
			flAnger = intensity * ( 1.0f - fearFactor );
		}
	}

	// pain momentarily amplifies current emotional state
	/*
	float deltaHealth = actualHealth - m_lastActualHealth;
	float painRatio = ( m_lastActualHealth == 0.0f || deltaHealth >= 0.0f ) ? 0.0f : ( -deltaHealth / m_lastActualHealth );
	m_lastActualHealth = actualHealth;

	if ( painRatio > 0.025f )
	{
	OnFlinch();
	}
	*/

	if ( m_flinchTimer.HasStarted() && !m_flinchTimer.IsElapsed() )
	{
		flAnger = MAX( flAnger, m_flinchTimer.GetRemainingRatio() );
		flFear *= ( 1.0f - flAnger );
	}

	// continuously firing our weapon makes us mad
	if ( m_continuousFiringTimer.HasStarted() )
	{
		// ramp up
		const float angryFireTime = 5.0f;
		flAnger = m_continuousFiringTimer.GetElapsedTime() / angryFireTime;
		flAnger = clamp( flAnger, 0.0f, 1.0f );

		// Ramp down
		const float angryCooldownStartTime = 3.0f;
		const float angryCooldownEndTime = 5.0f;
		float timeSinceFiring = GetTimeSinceLastFiredWeapon();
		if ( timeSinceFiring > angryCooldownStartTime )
		{
			float maxAnger = 1.0f - (timeSinceFiring - angryCooldownStartTime) / (angryCooldownEndTime - angryCooldownStartTime);
			flAnger = MIN( flAnger, maxAnger );
		}

		flAnger = clamp( flAnger, 0.0f, 1.0f );
		flFear *= ( 1.0f - flAnger );
	}

	if ( SurvivorExpressionsAnger.GetFloat() >= 0 )
	{
		flAnger = SurvivorExpressionsAnger.GetFloat();
	}

	if ( SurvivorExpressionsFear.GetFloat() >= 0 )
	{
		flFear = SurvivorExpressionsFear.GetFloat();
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSurvivorFacialExpression( void )
{
	VPROF( "C_TerrorPlayer::UpdateSurvivorFacialExpression" );

	// Are we still alive?
	if ( !IsAlive() )
	{
		FacialExpressionDead();
		return;
	}

	if ( SurvivorExpressions.GetBool() )
	{
		for( int i=0; i<NUM_EXPRESSION_LEVELS; ++i )
		{
			SetFlexWeight( m_angryFlexController[i], 0.0f );
			SetFlexWeight( m_fearFlexController[i], 0.0f );
		}
	}
	SetFlexWeight( m_deadFlexController, 0 );

	// Determine emotional levels
	float anger = 0.0f, fear = 0.0f;
	CalculateFearAndAngerLevels( fear, anger );

	if ( SurvivorExpressions.GetBool() )
	{
		if ( anger >= fear )
		{
			if ( anger > 0.667f )
			{
				UpdateFacialExpressionScene( "exp_angry_level_3_01.vcd" );
				m_flFacialExpressionTime = 0.0f;
			}
			else if ( anger > 0.333f )
			{
				UpdateFacialExpressionScene( "exp_angry_level_2_01.vcd" );
				m_flFacialExpressionTime = 0.0f;
			}
			else if ( anger > 0.0f )
			{
				UpdateFacialExpressionScene( "exp_angry_level_1_01.vcd" );
				m_flFacialExpressionTime = 0.0f;
			}
			else
			{
				// Play an idle vcd.
				if ( m_flFacialExpressionTime < gpGlobals->curtime )
				{
					int nIdle = RandomInt( 0, 2 );
					switch ( nIdle )
					{
					case 0: { UpdateFacialExpressionScene( "exp_idle_01.vcd" ); break; }
					case 1: { UpdateFacialExpressionScene( "exp_idle_02.vcd" ); break; }
					default:
					case 2: { UpdateFacialExpressionScene( "exp_idle_03.vcd" ); break; }
					}

					// Time to next facial expression.
					m_flFacialExpressionTime = ( gpGlobals->curtime + L4D_FACIALIDLE_TIME );
				}
			}
		}
		else
		{
			if ( fear > 0.667f )
			{
				UpdateFacialExpressionScene( "exp_fear_level_3_01.vcd" );
			}
			else if ( fear > 0.333f )
			{
				UpdateFacialExpressionScene( "exp_fear_level_2_01.vcd" );
			}
			else
			{
				UpdateFacialExpressionScene( "exp_fear_level_1_01.vcd" );
			}

			// Reset facial expression time.
			m_flFacialExpressionTime = 0.0f;
		}
	}
	else
	{
		// set anger flex weights
		if ( m_angryFlexController[0] >= 0 )
		{
			const float inc = 1.0f / 3.0f;
			
			if ( anger <= inc )
			{
				float t = anger / inc;
				SetFlexWeight( m_angryFlexController[0], t );
				SetFlexWeight( m_angryFlexController[1], 0 );
				SetFlexWeight( m_angryFlexController[2], 0 );
			}
			else if ( anger <= 2.0f * inc )
			{
				float t = ( anger - inc ) / inc;		
				SetFlexWeight( m_angryFlexController[0], 1.0f - t );
				SetFlexWeight( m_angryFlexController[1], t );
				SetFlexWeight( m_angryFlexController[2], 0 );
			}
			else
			{
				float t = ( anger - ( 2.0f * inc ) ) / inc;
				SetFlexWeight( m_angryFlexController[0], 0 );
				SetFlexWeight( m_angryFlexController[1], 1.0f - t );
				SetFlexWeight( m_angryFlexController[2], t );
			}
		}

		// set fear flex weights
		if ( m_fearFlexController[0] >= 0 )
		{
			const float inc = 1.0f / 3.0f;

			if ( fear <= inc )
			{
				float t = fear / inc;
				SetFlexWeight( m_fearFlexController[0], t );
				SetFlexWeight( m_fearFlexController[1], 0 );
				SetFlexWeight( m_fearFlexController[2], 0 );
			}
			else if ( fear <= 2.0f * inc )
			{
				float t = ( fear - inc ) / inc;		
				SetFlexWeight( m_fearFlexController[0], 1.0f - t );
				SetFlexWeight( m_fearFlexController[1], t );
				SetFlexWeight( m_fearFlexController[2], 0 );
			}
			else
			{
				float t = ( fear - ( 2.0f * inc ) ) / inc;
				SetFlexWeight( m_fearFlexController[0], 0 );
				SetFlexWeight( m_fearFlexController[1], 1.0f - t );
				SetFlexWeight( m_fearFlexController[2], t );
			}
		}
	}

	if ( LookAtDebug.GetInt() == entindex() )
	{
		NDebugOverlay::HorzArrow( EyePosition(), m_viewtarget, 0.5, 0, 255, 0, 128, true, 0.1f );
	}

	// blinking
	if ( m_blinkTimer.IsElapsed() )
	{
		m_blinktoggle = !m_blinktoggle;
		m_blinkTimer.Start( RandomFloat( 1.5f, 4.0f ) );
	}

#if 0
	// FIXME: this is sticky, needs to be made intermittent. Also, not all that useful since the eye target code is more active
	if ( m_eyeSaccadeTimer.IsElapsed() )
	{
		m_eyeSaccadeTimer.Start( RandomFloat( 0.33f, 3.0f ) );

		m_eyeSaccadeYaw = RandomFloat( 30.0f * RandomFloat( -1.0f, 1.0f ) );
		m_eyeSaccadePitch = RandomFloat( 15.0f * RandomFloat( -1.0f, 1.0f ) );
	}
	SetFlexWeight( m_eyeRightLeftFlexController, m_eyeSaccadeYaw );
	SetFlexWeight( m_eyeUpDownFlexController, m_eyeSaccadePitch );
#endif
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateInfectedFacialExpression( void )
{
	VPROF( "C_TerrorPlayer::UpdateInfectedFacialExpression" );

	if ( IsA( ZOMBIE_BOOMER ) )
	{
		if ( GetPlayerAnimState()->IsGestureSlotPlaying( GESTURE_SLOT_ATTACK_AND_RELOAD, ACT_SECONDARYATTACK ) )
		{
			SetFlexWeight( m_mouthFlexController, GetPlayerAnimState()->GetGestureAnimLayer( GESTURE_SLOT_ATTACK_AND_RELOAD )->GetWeight() );
			m_mouthFlexTimer.Invalidate();
		}
		else
		{
			if ( !m_mouthFlexTimer.HasStarted() || m_mouthFlexTimer.IsElapsed() )
			{
				const float minMouthPoseTime = 0.5f;
				const float maxMouthPoseTime = 1.5f;
				float mouthPoseTime = RandomFloat( minMouthPoseTime, maxMouthPoseTime );
				m_mouthFlexTimer.Start( mouthPoseTime );

				const float minMouthPose = 0.0f;
				const float maxMouthPose = 0.6f;
				m_mouthFlexTarget = RandomFloat( minMouthPose, maxMouthPose );
			}

			float value = GetFlexWeight( m_mouthFlexController );
			const float weight = 0.2f;
			value = weight * m_mouthFlexTarget + (1-weight) * value;
			SetFlexWeight( m_mouthFlexController, value );
		}
	}
	else
	{
		SetFlexWeight( m_mouthFlexController, 0.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * We just started a flinch, presumably from being hit
 */
void C_TerrorPlayer::OnFlinch( void )
{
	// blink
	m_blinkTimer.Invalidate();

	m_flinchTimer.Start( 2.0f );
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsSurvivorInPeril( SurvivorCharacterType survivor )
{
	C_TerrorPlayer *survivorPlayer = GetPlayerByCharacter( survivor );
	if ( survivorPlayer != NULL )
	{
		if ( survivorPlayer->IsIT()
			|| survivorPlayer->IsTongueVictim()
			|| survivorPlayer->IsPounceVictim()
			|| survivorPlayer->IsJockeyVictim()
			|| survivorPlayer->IsIncapacitated()
			|| survivorPlayer->IsHangingFromLedge()
			|| survivorPlayer->IsHangingFromTongue() 
			|| survivorPlayer->IsPummelVictim())
		{
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType C_TerrorPlayer::GetNextTeammateToFocus( bool inPerilOnly )
{
	SurvivorCharacterType currSurvivor = FIRST_L4D2_SURVIVOR;
	if ( m_focusOnTeammate ) // if we are currently focused, go to the next survivor
	{
		if ( m_teammateInFocus < NUM_SURVIVOR_CHARACTERS - 1 )
		{
			currSurvivor = static_cast<SurvivorCharacterType>(m_teammateInFocus + 1);
		}
		else
		{
			currSurvivor = FIRST_L4D2_SURVIVOR;
		}
	}

	SurvivorCharacterType characterToStop = currSurvivor;
	while ( currSurvivor != m_teammateInFocus )
	{
		C_TerrorPlayer *survivor = GetPlayerByCharacter( currSurvivor );
		if ( survivor != NULL && survivor != GetLocalPlayer() && survivor->IsAlive() )
		{
			if ( !inPerilOnly || ( inPerilOnly && IsSurvivorInPeril( currSurvivor ) ) )
			{
				return currSurvivor;
			}
		}

		if ( currSurvivor < NUM_SURVIVOR_CHARACTERS - 1 )
		{
			currSurvivor = static_cast<SurvivorCharacterType>(currSurvivor + 1);
		}
		else
		{
			currSurvivor = FIRST_L4D2_SURVIVOR;
		}

		if ( currSurvivor == characterToStop )
		{
			break;
		}
	}

	return INVALID_SURVIVOR_CHARACTER;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsAbilityTarget( void ) const
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	return m_Glow[ nSlot ].m_isAbilityTarget;
}



//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::GetGlowColor( float *r, float *g, float *b, float *a ) const
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	*r = 0.0f;
	*g = 0.0f;
	*b = 0.0f;
	*a = m_Glow[ nSlot ].m_glowAlpha;

	C_TerrorPlayer *localPlayer = GetLocalTerrorPlayer();
	if ( !CTerrorGameRules::HasPlayerControlledZombies() || ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SPECTATOR ) || !spec_keep_team_glows.GetBool()
			|| ( localPlayer && localPlayer->GetObserverMode() == OBS_MODE_DEATHCAM ) )
	{
		localPlayer = GetLocalOrSpectatedTerrorPlayer();
	}

	// Sometimes survivors aren't allowed to see the glows of other survivors (PZ's can still see them)
	bool bDisableSurvivorGlowsForSurvivors = localPlayer->IsOnASurvivorTeam() && ( !m_bSurvivorGlowEnabled || sv_disable_glow_survivors.GetBool() );
	if ( !localPlayer || localPlayer == this || bDisableSurvivorGlowsForSurvivors )
	{
		*r = 0.0f;
		*g = 0.0f;
		*b = 0.0f;
		*a = 0.0f;
		return;
	}

	if ( m_Glow[ nSlot ].m_isAbilityTarget )
	{
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = AbilityGlowColorBlindRed.GetFloat();
			*g = AbilityGlowColorBlindGreen.GetFloat();
			*b = AbilityGlowColorBlindBlue.GetFloat();
		}
		else
		{
			*r = AbilityGlowRed.GetFloat();
			*g = AbilityGlowGreen.GetFloat();
			*b = AbilityGlowBlue.GetFloat();
		}
	}
	else if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		if ( IsIT() )
		{
			if ( IsOnASurvivorTeam() )
			{
				*r = SurvivorVomitVictimRed.GetFloat();
				*g = SurvivorVomitVictimGreen.GetFloat();
				*b = SurvivorVomitVictimBlue.GetFloat();
				*a = 1.0f;
			}
			else
			{
				*r = InfectedVomitVictimRed.GetFloat();
				*g = InfectedVomitVictimGreen.GetFloat();
				*b = InfectedVomitVictimBlue.GetFloat();
				*a = 1.0f;
			}
		}
		else if ( !IsOnASurvivorTeam() )
		{
			// Do nothing!
		}
		else if ( IsIncapacitated() || IsPounceVictim() || IsPummelVictim() || IsTongueVictim() || IsJockeyVictim() || IsHangingFromLedge() || !IsAlive() )
		{
			*r = SurvivorHurtGlowRed.GetFloat();
			*g = SurvivorHurtGlowGreen.GetFloat();
			*b = SurvivorHurtGlowBlue.GetFloat();

			if ( IsAlive() ) // Force full glow if alive
				*a = 1.0f;
		}
		else
		{
			*r = SurvivorGlowRed.GetFloat();
			*g = SurvivorGlowGreen.GetFloat();
			*b = SurvivorGlowBlue.GetFloat();
		}
	}
	else
	{
		if ( IsIT() )
		{
			*r = InfectedVomitVictimRed.GetFloat();
			*g = InfectedVomitVictimGreen.GetFloat();
			*b = InfectedVomitVictimBlue.GetFloat();
			*a = 1.0f;
		}
		else if ( IsOnASurvivorTeam() )
		{

			// Health colors  
			const HealthRangeType healthRange = 
				SurvivorHealthGlowIncludeBuffer.GetBool() ? 
					GetHealthRange( IsIncapacitated(), IsGoingToDie(), GetHealth(), GetMaxHealth(), GetHealthBuffer() ) 
					:
					GetHealthRange( IsIncapacitated(), IsGoingToDie(), GetHealth(), GetMaxHealth() );


			GetSurvivorHealthGlowColor(healthRange, r, g, b);


			// do a little light / dark pulse if the character is bleeding out? 
			if ( SurvivorHealthBleedPulse.GetBool() && GetHealthBuffer() > 0 )	
			{	
				const float speed = SurvivorHealthBleedPulseSpeed.GetFloat();		
				const float amount = SurvivorHealthBleedPulseAmount.GetFloat();
				const float t = gpGlobals->curtime * speed;
				//const float d = t - floor(t);			// 0....1 saw up
				//const float d = 1 - (t - floor(t));	// 1....0 saw down
				//const float d = (sin(t) + 1) * .5f;	// 0...1...0 sine 
				const float d = sin(t);					// -1...1...-1 sine 
				const float pulse = 1.0f + (d * amount);		
				*r *= pulse;
				*g *= pulse;
				*b *= pulse;
			}


			// periodically pop from current health to non buffered health?
#if 0
			
			static bool popBleedColor = false;
			if ( popBleedColor && GetHealthBuffer() > 0 )	
			{	
				const HealthRangeType lowerRange = GetHealthRange( IsIncapacitated(), IsGoingToDie(), GetHealth(), GetMaxHealth(), 0 );
				if ( healthRange != lowerRange )
				{
					static float speed = 4;	
					const float t = gpGlobals->curtime * speed;
					static float threshold = .5;
					if ( sin(t) > threshold )
					{
						GetSurvivorHealthGlowColor(lowerRange, r, g, b);
					}
				}
			}
#endif

		}
		else
		{
			// see other infected
			if ( IsGhost() || (IsA( ZOMBIE_TANK ) && IsEffectActive( EF_NODRAW )) )
			{
				*r = InfectedGhostGlowRed.GetFloat();
				*g = InfectedGhostGlowGreen.GetFloat();
				*b = InfectedGhostGlowBlue.GetFloat();
			}
			else
			{
				*r = InfectedGlowRed.GetFloat();
				*g = InfectedGlowGreen.GetFloat();
				*b = InfectedGlowBlue.GetFloat();
			}
		}
	}

	if ( IsX360() )
	{
		*r = SrgbGammaTo360Gamma( *r );
		*g = SrgbGammaTo360Gamma( *g );
		*b = SrgbGammaTo360Gamma( *b );
	}

	*r *= GlowBrightness.GetFloat();
	*g *= GlowBrightness.GetFloat();
	*b *= GlowBrightness.GetFloat();
}


void C_TerrorPlayer::GetSurvivorHealthGlowColor(const HealthRangeType healthRange, float *r, float *g, float *b) const
{
	switch ( healthRange )
	{
	case HEALTH_CRITICAL:
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = SurvivorHealthCritColorBlindRed.GetFloat();
			*g = SurvivorHealthCritColorBlindGreen.GetFloat();
			*b = SurvivorHealthCritColorBlindBlue.GetFloat();
		}
		else
		{
			*r = SurvivorHealthCritRed.GetFloat();
			*g = SurvivorHealthCritGreen.GetFloat();
			*b = SurvivorHealthCritBlue.GetFloat();
		}
		break;

	case HEALTH_LOW:
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = SurvivorHealthLowColorBlindRed.GetFloat();
			*g = SurvivorHealthLowColorBlindGreen.GetFloat();
			*b = SurvivorHealthLowColorBlindBlue.GetFloat();
		}
		else
		{
			*r = SurvivorHealthLowRed.GetFloat();
			*g = SurvivorHealthLowGreen.GetFloat();
			*b = SurvivorHealthLowBlue.GetFloat();
		}
		break;

	case HEALTH_MEDIUM:
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = SurvivorHealthMediumColorBlindRed.GetFloat();
			*g = SurvivorHealthMediumColorBlindGreen.GetFloat();
			*b = SurvivorHealthMediumColorBlindBlue.GetFloat();
		}
		else
		{
			*r = SurvivorHealthMediumRed.GetFloat();
			*g = SurvivorHealthMediumGreen.GetFloat();
			*b = SurvivorHealthMediumBlue.GetFloat();
		}
		break;

	case HEALTH_HIGH:
	default:
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = SurvivorHealthHighColorBlindRed.GetFloat();
			*g = SurvivorHealthHighColorBlindGreen.GetFloat();
			*b = SurvivorHealthHighColorBlindBlue.GetFloat();
		}
		else
		{
			*r = SurvivorHealthHighRed.GetFloat();
			*g = SurvivorHealthHighGreen.GetFloat();
			*b = SurvivorHealthHighBlue.GetFloat();
		}
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
// Updates this player's glow as seen by the active splitscreen player
void C_TerrorPlayer::UpdateGlow( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	C_TerrorPlayer *localPlayer = GetLocalTerrorPlayer();
	if ( !CTerrorGameRules::HasPlayerControlledZombies() || ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SPECTATOR ) || !spec_keep_team_glows.GetBool()
		|| ( localPlayer && localPlayer->GetObserverMode() == OBS_MODE_DEATHCAM ) )
	{
		localPlayer = GetLocalOrSpectatedTerrorPlayer();
	}

	float flLastGlowAlpha = m_Glow[ nSlot ].m_glowAlpha;

	if ( !localPlayer || ( localPlayer == this ) )
	{
		m_Glow[ nSlot ].m_glowAlpha = 0.0f;
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		return;
	}

	// Server says don't interpolate this frame (we were teleported) - set glow to 0 so we fade back in.
	if ( IsEffectActive( EF_NOINTERP ) || Teleported() )
	{
		m_Glow[ nSlot ].m_glowAlpha = 0.0f;
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		m_Glow[ nSlot ].m_outOfSightTimer.Start();
		return;
	}

	if ( !localPlayer->IsAlive() && !( spec_keep_team_glows.GetBool() && localPlayer->GetObserverMode() != OBS_MODE_DEATHCAM ) )
	{
		if ( !GetLocalTerrorPlayer()->IsA( ZOMBIE_BOOMER ) || !IsIT() )
		{
			m_Glow[ nSlot ].m_glowAlpha = 0.0f;
			m_Glow[ nSlot ].m_isAbilityTarget = false;
			return;
		}
	}

	if ( IsDormant() )
	{
		m_Glow[ nSlot ].m_glowAlpha = 0.0f;
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		return;
	}

	C_BaseEntity *renderEntity = GetSurvivorRescue();
	if ( !renderEntity )
		renderEntity = this;

	if ( !IsAlive() )
	{
		if ( renderEntity->IsPlayer() )
		{
			m_Glow[ nSlot ].m_glowAlpha = 0.0f;
			m_Glow[ nSlot ].m_isAbilityTarget = false;
			return;
		}
	}

	if ( GetLocalTerrorPlayer()->GetTeamNumber() == TEAM_ZOMBIE && IsIT() )
	{
		m_Glow[ nSlot ].m_glowAlpha = 1.0f;
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		return;
	}

	Vector eyePosition = MainViewOrigin(nSlot);
	Vector eyeForward = MainViewForward(nSlot);
	
	Vector dirToPlayer = renderEntity->EyePosition() - eyePosition;
	dirToPlayer.NormalizeInPlace();

	const float MinEyeDot = 0.45f;	// Beyond that, we're off the edge of the screen and not worth drawing
	float eyeDot = eyeForward.Dot( dirToPlayer );
	if ( eyeDot < MinEyeDot )
	{
		m_Glow[ nSlot ].m_glowAlpha = 0.0f;
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		if ( !m_Glow[ nSlot ].m_outOfSightTimer.HasStarted() )
			m_Glow[ nSlot ].m_outOfSightTimer.Start();
		return;
	}

	if ( !IsAlive() )
	{
		if ( !renderEntity->IsPlayer() )
		{
			m_Glow[ nSlot ].m_glowAlpha = 1.0f;
			m_Glow[ nSlot ].m_isAbilityTarget = false;
			return;
		}
	}

	bool bDoGlowBehindWalls = false;
	if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( IsOnASurvivorTeam() )
		{
			// Non-targeted survivors show up based on noise
			m_Glow[ nSlot ].m_glowAlpha = GetNoiseLevel() / 255.0f;	
			m_Glow[ nSlot ].m_isAbilityTarget = false;
		}
		else if ( GetTeamNumber() == TEAM_ZOMBIE )
		{
			if ( IsGhost() || (IsA( ZOMBIE_TANK ) && IsEffectActive( EF_NODRAW )) )
			{
				m_Glow[ nSlot ].m_glowAlpha = 1.0f;
				m_Glow[ nSlot ].m_isAbilityTarget = false;
				return;
			}
			else
			{
				// glow fellow infected when they're behind walls and far away
				bDoGlowBehindWalls = true;
			}
		}
	}
	else
	{
		bDoGlowBehindWalls = true;
	}
	
	if ( bDoGlowBehindWalls )
	{
		// Survivors and pure specs see survivors through walls and far away
		m_Glow[ nSlot ].m_isAbilityTarget = false;
		m_Glow[ nSlot ].m_glowAlpha = 0.0f;
		if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR && GetTeamNumber() == TEAM_ZOMBIE )
		{
			if ( IsA( ZOMBIE_HUNTER ) && IsPouncing() && ( localPlayer != GetPounceVictim() ) )
			{
				m_Glow[ nSlot ].m_isAbilityTarget = true;
				m_Glow[ nSlot ].m_glowAlpha = 1.0f;
			}
			if ( IsA( ZOMBIE_CHARGER ) && IsPummeling() && ( localPlayer != GetPummelVictim() ) )
			{
				m_Glow[ nSlot ].m_isAbilityTarget = true;
				m_Glow[ nSlot ].m_glowAlpha = 1.0f;
			}
			if ( IsA( ZOMBIE_JOCKEY ) && IsJockeyAttacker() && ( localPlayer != GetJockeyVictim() ) )
			{
				m_Glow[ nSlot ].m_isAbilityTarget = true;
				m_Glow[ nSlot ].m_glowAlpha = 1.0f;
			}
			return;
		}
		else if ( localPlayer->IsIncapacitated() && localPlayer != this )
		{
			// This is a survivor, and the local player is incapacitated.  We should glow so the local player doesn't shoot us.
			m_Glow[ nSlot ].m_glowAlpha = 1.0f;
			return;
		}

		bool bIsInSight = localPlayer->IsLineOfSightClear( this, C_BaseCombatCharacter::IGNORE_ACTORS );
		if ( bIsInSight )
		{
			// Start the fade out timer
			if ( !m_Glow[ nSlot ].m_fadeAwayTimer.HasStarted() )
				m_Glow[ nSlot ].m_fadeAwayTimer.StartFromTime( gpGlobals->curtime - clamp( 1.0f - flLastGlowAlpha, 0.0f, 1.0f ) * SurvivorVisionFadeOutTime.GetFloat() );

			// Invalidate the fade in timer
			m_Glow[ nSlot ].m_outOfSightTimer.Invalidate();

			// Calculate glow if fading out
			if ( m_Glow[ nSlot ].m_fadeAwayTimer.GetElapsedTime() < SurvivorVisionFadeOutTime.GetFloat() )
				m_Glow[ nSlot ].m_glowAlpha = 1.0f - clamp( m_Glow[ nSlot ].m_fadeAwayTimer.GetElapsedTime() / SurvivorVisionFadeOutTime.GetFloat(), 0.0f, 1.0f );
		}
		else
		{
			if ( !m_Glow[ nSlot ].m_outOfSightTimer.HasStarted() )
				m_Glow[ nSlot ].m_outOfSightTimer.Start();

			m_Glow[ nSlot ].m_glowAlpha = 1.0f;

			float survivorMultiplier = 1.0f;
			if ( m_Glow[ nSlot ].m_outOfSightTimer.GetElapsedTime() < SurvivorVisionDelay.GetFloat() )
				survivorMultiplier = 0.0f;
			else if ( m_Glow[ nSlot ].m_outOfSightTimer.GetElapsedTime() < SurvivorVisionDelay.GetFloat() + SurvivorVisionFadeInTime.GetFloat() )
				survivorMultiplier = ( m_Glow[ nSlot ].m_outOfSightTimer.GetElapsedTime() - SurvivorVisionDelay.GetFloat() ) / SurvivorVisionFadeInTime.GetFloat();

			m_Glow[ nSlot ].m_glowAlpha *= survivorMultiplier;

			m_Glow[ nSlot ].m_fadeAwayTimer.Invalidate();
		}

		if ( IsTongueVictim() || IsPounceVictim() || IsIncapacitated() || IsPummelVictim() || IsJockeyVictim() )
		{
			m_Glow[ nSlot ].m_glowAlpha = 1.0f;
		}

		float cameraDistance = ( localPlayer->EyePosition() - EyePosition() ).Length();
		cameraDistance *= localPlayer->GetFOVDistanceAdjustFactor();

		float rangeAlpha = 0.0f;

		float NoGlowAlpha = 0.0f;
		float NoGlowDistance = 500.0f;
		float FullGlowDistance = 1500.0f;
		if ( cameraDistance <= NoGlowDistance )
		{
			rangeAlpha = 0.0f;
		}
		else if ( cameraDistance >= FullGlowDistance )
		{
			rangeAlpha = 1.0f;
		}
		else
		{
			rangeAlpha = 1.0f - ( FullGlowDistance - cameraDistance ) / ( FullGlowDistance - NoGlowDistance );	// 0..1
			rangeAlpha = powf( rangeAlpha, cl_glow_range_exp.GetFloat() );
			rangeAlpha = NoGlowAlpha + rangeAlpha * (1 - NoGlowAlpha);	// NoGlowAlpha..1
		}

		rangeAlpha = MIN( GlowBrightness.GetFloat() * 1.5f, rangeAlpha );
		m_Glow[ nSlot ].m_glowAlpha = MAX( m_Glow[ nSlot ].m_glowAlpha, rangeAlpha );
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::OnInternalDrawModel( ClientModelRenderInfo_t *pInfo )
{
	if ( GetITPercent() > 0.0f )
	{
		// This is the skin with a proxy and a detail texture for the boomer barf.
		pInfo->skin = 1;
	}
	else
	{
		// This is the skin without a proxy and a detail texture for the boomer barf.  Use this to save fillrate perf when possible.
		pInfo->skin = 0;
	}

	return BaseClass::OnInternalDrawModel( pInfo );
}


//--------------------------------------------------------------------------------------------------------
int C_TerrorPlayer::DrawModel( int flags, const RenderableInstance_t &instance )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( ( flags & STUDIO_RENDER ) && ( flags & STUDIO_SHADOWDEPTHTEXTURE ) == 0 )
	{
		m_renderFrame[ nSlot ] = gpGlobals->framecount;

		if ( instance.m_nAlpha == 0 )
		{
			return 0;
		}
	}

	bool bUsingStencil = false;
	if ( !( flags & STUDIO_DONOTMODIFYSTENCILSTATE ) && ( flags & STUDIO_RENDER ) && !( flags & STUDIO_SHADOWDEPTHTEXTURE ) )
	{
		ShaderStencilState_t state;
		bUsingStencil = ComputeStencilState( &state );
		if ( bUsingStencil )
		{
			VPROF_INCREMENT_COUNTER( "glow_player", 1 );
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->SetStencilState( state );
		}
		else
		{
			if ( flags & STUDIO_RENDER )
			{
				VPROF_INCREMENT_COUNTER( "normal_player", 1 );
			}
		}
	}

	int ret = BaseClass::DrawModel( flags, instance );

	if ( bUsingStencil )
	{
		CMatRenderContextPtr pRenderContext( materials );
		ShaderStencilState_t state;
		state.m_bEnable = false;
		#if defined( _X360 )
			state.m_bHiStencilEnable = false;
			state.m_bHiStencilWriteEnable = false;
		#endif
		pRenderContext->SetStencilState( state );
	}

	return ret;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	float flR, flG, flB, flGlowAlpha;
	GetGlowColor( &flR, &flG, &flB, &flGlowAlpha );
	uint32 nMask = 0;

	if ( flGlowAlpha > 0.0f )
	{
		if ( m_Glow[ nSlot ].m_isAbilityTarget || !IsOnASurvivorTeam() )
		{
			C_TerrorPlayer* pLocalPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
			if ( pLocalPlayer )
			{
				nMask = 0x8; // Tonemapping uses 0x1, medkits use 0x2, deferred shadow mask uses 0x4
			}
			else
			{
				nMask = 0x2; // Use item and ability target use 0x2
			}
		}
		else
		{
			nMask = 0x8; // Tonemapping uses 0x1, medkits use 0x2, deferred shadow mask uses 0x4
		}
	}

	if ( nMask == 0 )
	{
		return false;
	}

	pStencilState->m_bEnable = true;
	pStencilState->m_nWriteMask = nMask;
	pStencilState->m_nReferenceValue = nMask;
	pStencilState->m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
	pStencilState->m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
	pStencilState->m_FailOp = SHADER_STENCILOP_KEEP;
	pStencilState->m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;

	return true;
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::BuildTransformations( CStudioHdr *hdr, Vector *pos, Quaternion q[], const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed )
{
	BaseClass::BuildTransformations( hdr, pos, q, cameraTransform, boneMask, boneComputed );

	if ( !hdr )
		return;

	// This is sort of a hack.  Because survivors are individually scaled, we need to apply a scale factor to the bones
	// that items are attached to so that those items are scaled to match (since the items are bonemerged and skinned to 
	// the attachment bone).  Additionally, some bones want their positions scaled relative to their parent bone because 
	// they're used for things like ammo clips and their position needs to line up with the scaled position of the gun 
	// they're supposed to fit into.  
	//
	// So, after BuildTransformations is done on the base animating, we do some scale/transform fixups on specific bones.

	if ( IsOnASurvivorTeam() )
	{
		const int curModelIndex = GetModelIndex();
		if ( curModelIndex != m_nBoneScaleListInitializedToModel )
		{
			m_boneScaleList.RemoveAll();
			m_bonePosScaleList.RemoveAll();

			for ( int i = 0; i < hdr->numbones(); i++ )
			{
				const mstudiobone_t *pBone = hdr->pBone( i );

				if ( pBone == NULL )
					continue;

				if ( ( Q_stricmp( pBone->pszName(), "ValveBiped.weapon_bone" ) == 0 ) ||
					 ( Q_stricmp( pBone->pszName(), "ValveBiped.weapon_bone_Clip" ) == 0 ) ||
					 ( Q_stricmp( pBone->pszName(), "ValveBiped.L_weapon_bone" ) == 0 ) ||
					 ( Q_stricmp( pBone->pszName(), "ValveBiped.weapon_bone_extra" ) == 0 ) )
				{
					m_boneScaleList.AddToTail( i );
				}

				if ( ( Q_stricmp( pBone->pszName(), "ValveBiped.weapon_bone_Clip" ) == 0 ) ||
					 ( Q_stricmp( pBone->pszName(), "ValveBiped.weapon_bone_extra" ) == 0 ) )
				{
					m_bonePosScaleList.AddToTail( i );
				}
			}

			m_fScaleFactor = GetCharacterScale( GetCharacter() );

			m_nBoneScaleListInitializedToModel = curModelIndex;
		}

		if ( IsBoneCacheValid() && ( m_fScaleFactor != 1.0f ) )
		{
			for ( int i = 0; i < m_boneScaleList.Count(); i++ )
			{
				const mstudiobone_t *pBone = hdr->pBone( m_boneScaleList[i] );

				if ( pBone && pBone->flags & m_BoneAccessor.GetWritableBones() )
				{
					matrix3x4_t &transform = GetBoneForWrite( m_boneScaleList[i] );

					VectorScale( transform[0], m_fScaleFactor, transform[0] );
					VectorScale( transform[1], m_fScaleFactor, transform[1] );
					VectorScale( transform[2], m_fScaleFactor, transform[2] );
				}
			}

			for ( int i = 0; i < m_bonePosScaleList.Count(); i++ )
			{
				const mstudiobone_t *pBone = hdr->pBone( m_bonePosScaleList[i] );
				const mstudiobone_t *pParentBone = hdr->pBone( pBone->parent );

				if ( pBone && pBone->flags & m_BoneAccessor.GetWritableBones() && 
					 pParentBone && pParentBone->flags & m_BoneAccessor.GetWritableBones() )
				{
					matrix3x4_t &transform = GetBoneForWrite( m_bonePosScaleList[i] );
					matrix3x4_t &parenttransform = GetBoneForWrite( pBone->parent );

					Vector ourPos( transform[0][3], transform[1][3], transform[2][3] );
					Vector parentPos( parenttransform[0][3], parenttransform[1][3], parenttransform[2][3] );

					Vector newPos = ourPos +  ( parentPos - ourPos ) * ( 1.0f - m_fScaleFactor );

					transform[0][3] = newPos.x;
					transform[1][3] = newPos.y;
					transform[2][3] = newPos.z;
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsRendered( void ) const
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	return m_renderFrame[ nSlot ] == gpGlobals->framecount;
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::GetRenderData( void *pData, ModelDataCategory_t nCategory )
{
	if ( nCategory == MODEL_DATA_STENCIL )
	{
		// Stencil data is only asked for during main scene rendering. Getting called like this indicates
		// that the character is being rendered through the model fastpath, so we mark it as rendered this frame.
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
		m_renderFrame[ nSlot ] = gpGlobals->framecount;
	}
	
	return BaseClass::GetRenderData( pData, nCategory );
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::CreateSplashes( bool isRunning, bool leftFoot, bool placeOnGround, Vector *footOrigin, bool *footInWater, bool *kneeInWater )
{
	if ( IsGhost() )
	{
		if ( footOrigin )
		{
			*footOrigin = GetAbsOrigin();
		}
		if ( footInWater )
		{
			*footInWater = false;
		}
		if ( kneeInWater )
		{
			*kneeInWater = false;
		}
		return;
	}

	BaseClass::CreateSplashes( isRunning, leftFoot, placeOnGround, footOrigin, footInWater, kneeInWater );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::PlayJumpStartSound( void )
{
}


//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetITPercent( void ) const
{
	if ( !m_itTimer.HasStarted() || m_itTimer.IsElapsed() )
		return 0.0f;

	const float timeElapsed = MAX( m_itTimer.GetElapsedTime(), 0 );
	const float fadeInInterval = SurvivorITFadeInInterval.GetFloat();
	if ( timeElapsed < fadeInInterval )
	{
		return timeElapsed / fadeInInterval;
	}

	const float timeRemaining = m_itTimer.GetRemainingTime();
	const float fadeOutInterval = SurvivorITFadeOutInterval.GetFloat();
	if ( timeRemaining < fadeOutInterval )
	{
		return timeRemaining / fadeOutInterval;
	}

	// No fade in - just pop on
	return 1.0f;
}


//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetBloodyHandsPercent( void ) const
{
	if ( UTIL_IsLowViolence() )
		return 0.0f;

	return ( 0.1f * m_iBloodyHandsLevel );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdatePounceFlyLoop( void )
{
	if ( !IsLocalPlayer( this ) )
		return;

	PlayerCollector players( TEAM_ZOMBIE, PlayerCollector::ALIVE, ZOMBIE_HUNTER );
	ForEachTerrorPlayer( players );
	players.SortByRangeTo( GetAbsOrigin() );

	// Pick the closest pouncing hunter to hear
	C_TerrorPlayer *hunter = NULL;
	for ( int i=0; i<players.m_playerVector.Count(); ++i )
	{
		if ( players.m_playerVector[i]->IsAttemptingToPounce() )
		{
			hunter = players.m_playerVector[i];
			break;
		}
	}

	if ( !hunter )
	{
		StopPounceFlyLoop();
		return;
	}

	if ( m_pounceFlyLoopEntity.Get() != hunter )
	{
		StopPounceFlyLoop();	// clear out any fly loops from other hunters
	}

	float targetVolume = 0.0f;
	float distance = hunter->GetAbsOrigin().AsVector2D().DistTo( hunter->m_pounceStartPosition.Get().AsVector2D() );
	if ( distance > HUNTER_POUNCE_DAMAGE_RANGE_MIN )
	{
		if ( distance >= HUNTER_POUNCE_DAMAGE_RANGE_MAX )
		{
			targetVolume = 1.0f;
		}
		else
		{
			targetVolume = ( distance - HUNTER_POUNCE_DAMAGE_RANGE_MIN ) / ( HUNTER_POUNCE_DAMAGE_RANGE_MAX - HUNTER_POUNCE_DAMAGE_RANGE_MIN );
		}
	}

	if ( targetVolume <= 0.0f )
	{
		StopPounceFlyLoop();
		return;
	}

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	if ( !m_pounceFlyLoop )
	{
		// Start the fly loop
		CSingleUserRecipientFilter filter( this );
		filter.MakeReliable();
		m_pounceFlyLoop = controller.SoundCreate( filter, hunter->entindex(), "HunterZombie.Pounce.FlyLoop" );
		controller.Play( m_pounceFlyLoop, targetVolume, 100, 0.0f );
		m_pounceFlyLoopEntity = hunter;
	}
	else
	{
		// adjust the fly loop's volume
		controller.SoundChangeVolume( m_pounceFlyLoop, targetVolume, 0.1f );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::StopPounceFlyLoop( void )
{
	if ( !m_pounceFlyLoop )
		return;

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	controller.SoundDestroy( m_pounceFlyLoop );
	m_pounceFlyLoop = NULL;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::TestWallIntersection( int attachmentIndex )
{
	Vector center = EyePosition();
	Vector attachmentPos;
	if ( !GetAttachment( attachmentIndex, attachmentPos ) )
		return false;

	trace_t trace;
	UTIL_TraceLine( center, attachmentPos, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &trace );
	if ( !trace.startsolid && trace.DidHitWorld() )
	{
		Vector dir = trace.endpos - center;
		dir.NormalizeInPlace();

		surfacedata_t *psurfaceData = physprops->GetSurfaceData( trace.surface.surfaceProps );
		int iMaterial = psurfaceData->game.material;

		PerformCustomEffects( trace.endpos, trace, dir, iMaterial, 1.0f );
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateTankEffects( void )
{
	if ( !IsAlive() || !IsA( ZOMBIE_TANK ) )
		return;

	if ( !m_tankEffectTimer.IsElapsed() )
		return;

	m_tankEffectTimer.Start( 0.1f );

	if ( GetAbsVelocity().IsZero() )
		return;

	// Only play one impact effect on the left, either shoulder or elbow
	int attachmentIndex = LookupAttachment( "lshoulder" );
	if ( attachmentIndex > 0 )
	{
		if ( !TestWallIntersection( attachmentIndex ) )
		{
			attachmentIndex = LookupAttachment( "lelbow" );
			if ( attachmentIndex > 0 )
			{
				TestWallIntersection( attachmentIndex );
			}
		}
	}

	// Only play one impact effect on the right, either shoulder or elbow
	attachmentIndex = LookupAttachment( "rshoulder" );
	if ( attachmentIndex > 0 )
	{
		if ( !TestWallIntersection( attachmentIndex ) )
		{
			attachmentIndex = LookupAttachment( "relbow" );
			if ( attachmentIndex > 0 )
			{
				TestWallIntersection( attachmentIndex );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::IsSurpressingFiringSounds( void ) const
{
	return m_firingSoundSupressionTimer.HasStarted() && !m_firingSoundSupressionTimer.IsElapsed();
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::SurpressFiringSounds( float duration )
{
	m_firingSoundSupressionTimer.Start( duration );
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::StartSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget )
{
	switch ( event->GetType() )
	{
	case CChoreoEvent::SEQUENCE:
	case CChoreoEvent::GESTURE:
		return StartGestureSceneEvent( info, scene, event, actor, pTarget );
	case CChoreoEvent::LOOKAT:
		{
			m_lookAtTimer.Start( event->GetDuration() );
			m_lookAtEntity = pTarget;
			
			if ( m_blinkTimer.GetElapsedTime() > 1.0f )
			{
				m_blinktoggle = !m_blinktoggle;
				m_blinkTimer.Start( RandomFloat( 1.5f, 4.0f ) );
			}

			return false;
		}
	// 
	default:
		return BaseClass::StartSceneEvent( info, scene, event, actor, pTarget );
	}
}

//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::StartGestureSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget )
{
	// Get the (gesture) sequence.
	info->m_nSequence = LookupSequence( event->GetParameters() );
	if ( info->m_nSequence < 0 )
		return false;

	if ( !CanPlayGestureEvent() )
		return false;

	Activity sceneActivity = GetSequenceActivity( info->m_nSequence );
	if ( sceneActivity != ACT_INVALID )
	{
		GetPlayerAnimState()->StartGesture( GESTURE_SLOT_FIDGET, sceneActivity );
	}
	else
	{
		Warning( "StartGestureSceneEvent tried to start sequence '%s' (%d) without Activity!\n", GetSequenceName( info->m_nSequence ), info->m_nSequence );
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool C_TerrorPlayer::CanPlayGestureEvent( void )
{
	C_TerrorPlayer *player = this;

	if ( player->IsHangingFromLedge() )
	{
		return false;
	}

	if ( player->GetMoveType() == MOVETYPE_LADDER )
	{
		return false;
	}

	if( player->IsPerformingAction() )
	{
		return false;
	}

	if( player->IsRevivingSomeone() )
	{
		return false;
	}

	if( player->IsBeingRevived() )
	{
		return false;
	}

	if( player->IsHangingFromTongue() )
	{
		return false;
	}

	if ( player->GetUseEntity() )
	{
		return false;
	}

	if ( player->GetPushEntity() )
	{
		return false;
	}

	if ( player->IsPounceVictim() )
	{
		return false;
	}

	if ( player->IsJockeyVictim() )
	{
		return false;
	}

	if ( player->IsPummelVictim() )
	{
		return false;
	}

	if ( player->IsGettingUp() )
	{
		return false;
	}

	CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
	if ( pWeapon && pWeapon->IsReloading() )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *C_TerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType character )
{
	if ( !g_PR )
		return NULL;

	character = ConvertToInternalCharacter( character );

	for ( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		C_TerrorPlayer *player = static_cast<C_TerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( !g_PR->IsConnected( i ) )
			continue;

		if ( player->IsDormant() )
			continue;

		if ( !player->IsOnASurvivorTeam() )
			continue;

		if ( player->GetCharacter() != character )
			continue;

		return player;
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
CBaseCombatWeapon *C_TerrorPlayer::Weapon_GetSlot( int slot ) const
{
	if ( !C_BasePlayer::IsLocalPlayer( this ) )
	{
		Assert( false );
		return NULL;
	}

	int	targetSlot = slot;

	// Check for that slot being occupied already
	for ( int i=0; i < MAX_WEAPONS; i++ )
	{
		if ( GetWeapon(i) != NULL )
		{
			// If the slots match, it's already occupied
			if ( GetWeapon(i)->GetSlot() == targetSlot )
				return GetWeapon(i);
		}
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
wchar_t *C_TerrorPlayer::GetUseString( CBaseEntity *pActivator )
{
	if ( !IsOnASurvivorTeam() || !IsAlive() )
	{
		return L"";
	}

	C_TerrorPlayer *localPlayer = GetLocalOrInEyeTerrorPlayer();
	if ( !localPlayer || localPlayer->GetTeamNumber() != TEAM_SURVIVOR || this == localPlayer )
	{
		return L"";
	}

	if ( IsRadialMenuOpen( NULL, true ) )
	{
		return L"";
	}

	if ( IsBeingRevived() )
	{
		return L"";
	}

	if ( localPlayer->m_dragTarget.Get() == this )
	{
		return L"";
	}

	if ( IsIncapacitated() )
	{
		if ( IsHangingFromLedge() )
		{
			return UTIL_GetLocalizedKeyString( "+use", "L4D_Use_LedgeHang" );
		}
	}

	// Try offering a weapon
	C_TerrorWeapon *weapon = localPlayer->GetActiveTerrorWeapon();
	if ( !weapon )
	{
		return L"";
	}

	// TODO - does this code even run? Can eliminate GetPrimaryWeapon() from TerrorPlayerResource if it isn't

	switch( weapon->GetSlot() )
	{
	case WEAPON_SLOT_PRIMARY:
		if ( TerrorPlayerResource() && TerrorPlayerResource()->GetPrimaryWeapon( entindex() ) != WEAPON_NONE )
			return L"";
		break;

	case WEAPON_SLOT_SECONDARY:
		if ( weapon->IsDualWielding() )
		{
			bool recipientIsDualWielding = false;
			C_TerrorGun *otherWeapon = assert_cast< C_TerrorGun * >(GetActiveTerrorWeapon());
			if ( otherWeapon && otherWeapon->IsDualWielding() )
			{
				recipientIsDualWielding = true;
			}

			if ( recipientIsDualWielding )
			{
				// we've both got dualies
				return L"";
			}
		}
		else
		{
			return L"";	// can't give only pistol
		}
		break;

	default:
		break;
	}

	switch ( weapon->GetWeaponID() )
	{
	case WEAPON_PAIN_PILLS:
		if ( TerrorPlayerResource() && TerrorPlayerResource()->GetPillsSlot( entindex() ) == WEAPON_PAIN_PILLS )
		{
			return L"";
		}
		break;

	case WEAPON_FIRST_AID_KIT:
		if ( TerrorPlayerResource() && TerrorPlayerResource()->GetFirstAidSlot( entindex() ) == WEAPON_FIRST_AID_KIT )
		{
			return L"";
		}
		break;

	case WEAPON_MOLOTOV:
	case WEAPON_PIPE_BOMB:
	case WEAPON_VOMITJAR:
		if ( TerrorPlayerResource() && TerrorPlayerResource()->GetGrenade( entindex() ) != WEAPON_NONE )
		{
			return L"";
		}
		break;

	default:
		return L"";
		break;
	}

	const char *lowercaseKey = engine->Key_LookupBinding( "drop" );
	if ( !lowercaseKey )
	{
		return L"";
	}
	return UTIL_GetLocalizedKeyString( "drop", "L4D_Use_GiveItem", WeaponIDToDisplayName( weapon->GetWeaponID() ) );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::OnDoorUsed( C_BasePropDoor *door )
{
	int interactions = door->GetAvailableInteractions( this );

	bool canOpenClose = ( interactions & (C_BasePropDoor::OPEN_DOOR | C_BasePropDoor::CLOSE_DOOR ) ) != 0;
	bool canLockUnlock = ( interactions & (C_BasePropDoor::LOCK_DOOR | C_BasePropDoor::UNLOCK_DOOR ) ) != 0;

	if ( !canLockUnlock )
	{
		// Can only open or close
		if ( interactions & C_BasePropDoor::OPEN_DOOR )
		{
			engine->ClientCmd( "choose_opendoor\n" );
		}
		else
		{
			engine->ClientCmd( "choose_closedoor\n" );
		}
	}
	else if ( !canOpenClose )
	{
		// Can only lock or unlock
		if ( m_afButtonPressed & IN_USE )
		{
			if ( interactions & C_BasePropDoor::UNLOCK_DOOR )
			{
				engine->ClientCmd( "choose_unlockdoor\n" );
			}
			else
			{
				engine->ClientCmd( "choose_lockdoor\n" );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UseDoor( C_BasePropDoor *door )
{
	if ( door->IsDoorClosed() || door->IsDoorClosing() || door->IsDoorAjar() )
	{
		engine->ClientCmd( "choose_opendoor\n" );
	}
	else
	{
		engine->ClientCmd( "choose_closedoor\n" );
	}
}


//-----------------------------------------------------------------------------
// Prevent too many decals per frame on the 360... it's too expensive
//-----------------------------------------------------------------------------
static ConVar cl_player_max_decal_count( "cl_player_max_decal_count", "2", FCVAR_DEVELOPMENTONLY );

void C_TerrorPlayer::AddDecal( const Vector& rayStart, const Vector& rayEnd,
	const Vector& decalCenter, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal )
{
	// prevents any infected model decals on 360
	static int s_nLastDecalFrame = -1;
	static int s_nDecalCount = 0;
	if ( s_nLastDecalFrame != gpGlobals->framecount )
	{
		s_nDecalCount = 0;
		s_nLastDecalFrame = gpGlobals->framecount;
	}

	if ( ++s_nDecalCount >= cl_player_max_decal_count.GetInt() )
		return;

	BaseClass::AddDecal( rayStart, rayEnd, decalCenter, hitbox, decalIndex, doTrace, tr, maxLODToDecal );
}


//--------------------------------------------------------------------------------------------------------
// Client-side +USE is only for a few things
void C_TerrorPlayer::PlayerUse( CBaseEntity *pUseEntity )
{
	if ( !IsAlive() )
	{
		return;
	}

	if ( IsGhost() )
	{
		return;
	}

	if ( IsIncapacitated() )
	{
		return;
	}

	if ( ! ((m_nButtons | m_afButtonPressed | m_afButtonReleased) & IN_USE) )
	{
		return;
	}

#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret(); 
	Steamworks_SelfCheck(); 
#endif

	if ( !pUseEntity )
	{
		pUseEntity = FindUseEntity();
	}

	if ( !pUseEntity )
	{
		if ( TeammateInFocusEnabled.GetBool() && ( GetTeamNumber() == TEAM_SURVIVOR ) && ( m_afButtonPressed & IN_USE ) )
		{
			SurvivorCharacterType nextTeammateToFocus = GetNextTeammateToFocus( true );// first try to focus on a teammate in peril
			if ( nextTeammateToFocus == INVALID_SURVIVOR_CHARACTER )
			{
				// if we didnt find another player thats in peril, but our current focus is still in peril, dont change focus
				if ( m_teammateInFocus != INVALID_SURVIVOR_CHARACTER && IsSurvivorInPeril( m_teammateInFocus ) )
				{
					nextTeammateToFocus = m_teammateInFocus;
				}
				else
				{
					// however if no players are in peril, just cycle to the next teammate
					nextTeammateToFocus = GetNextTeammateToFocus( false );
				}
			}

			m_teammateInFocus = nextTeammateToFocus;

			if ( m_teammateInFocus < INVALID_SURVIVOR_CHARACTER ) 
			{
				m_focusOnTeammate = true;
			}
			else if ( m_focusOnTeammate == true )
			{
				m_focusOnTeammate = false;
			}
		}

		return;
	}

	C_BasePropDoor *door = dynamic_cast< C_BasePropDoor * >(pUseEntity);
	if ( door )
	{
		UseDoor( door );
	}
}

void C_TerrorPlayer::ResetMaxSpeed( void )
{
	SetMaxSpeed( GetRunTopSpeed() );
}

// Splitscreen uses the fov from splitscreen_config.txt; otherwise retail L4D2 uses the player's fov_desired
// (Multiplayer page FOV slider).
int C_TerrorPlayer::GetDefaultFOV( void ) const
{
	if ( VGui_IsSplitScreen() )
		return cl_fov.GetFloat();

	return (int)clamp( fov_desired.GetFloat(), 75.0f, 120.0f );
}

//--------------------------------------------------------------------------------------------------------
float C_TerrorPlayer::GetBecomeGhostAt( void )
{
	if ( TerrorPlayerResource() )
	{
		return TerrorPlayerResource()->GetBecomeGhostAt( entindex() );
	}

	return 0.f;
}

bool C_TerrorPlayer::ShouldPredict( void )
{
	if ( m_bForceNoPrediction )
		return false;

	return BaseClass::ShouldPredict();
}

//--------------------------------------------------------------------------------------------------------
// ClientSurvivorRescue related

//--------------------------------------------------------------------------------------------------------
const Vector& C_TerrorPlayer::GetRenderOrigin( void )
{
	C_BaseEntity *pRescue = GetSurvivorRescue();
	if ( pRescue )
	{
		return pRescue->GetRenderOrigin();
	}

	return BaseClass::GetRenderOrigin();
}

//--------------------------------------------------------------------------------------------------------
const QAngle& C_TerrorPlayer::GetRenderAngles( void )
{
	C_BaseEntity *pRescue = GetSurvivorRescue();
	if ( pRescue )
	{
		return pRescue->GetRenderAngles();
	}

	return BaseClass::GetRenderAngles();
}

//--------------------------------------------------------------------------------------------------------
C_BaseEntity *C_TerrorPlayer::GetSurvivorRescue( void )
{
	if ( IsAlive() || GetTeamNumber() != TEAM_SURVIVOR )
		return NULL;

	return C_SurvivorRescue::GetSurvivorRescueForPlayer( this );
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorPlayer::UpdateSequences( void )
{
	// We have to do this manually here because when we're dead, none of the normal
	// PlayerAnimState stuff gets called.
	if ( !IsAlive() && IsOnASurvivorTeam() )
	{
		if ( GetSurvivorRescue() )
		{
			int nCallSequence = SelectWeightedSequence( ACT_CALL_FOR_RESCUE );
			if ( ( GetSequence() != nCallSequence ) || ( GetCycle() > 0.99f ) )
			{
				ResetSequence( nCallSequence );
			}
		}
		else
		{
			ResetSequenceInfo();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
C_BaseAnimating *C_TerrorPlayer::GetAdditionalBoneSetupEnt( void )
{
	if ( GetMountedWeapon() )
	{
		return GetMountedWeapon();
	}

	return NULL;
}
