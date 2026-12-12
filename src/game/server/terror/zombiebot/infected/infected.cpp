// Infected.cpp
// A common infected zombie
// Author: Michael Booth, April 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved


#include "cbase.h"
#include "namedpoints.h"
#include "func_break.h"
#include "world.h"

#include "infected.h"
#include "infecteddying.h"

#include "director.h"
#include "zombiemanager.h"
#include "terrorplayer.h"
#include "functorutils.h"
#include "terrorfunctorutils.h"

#include "fmtstr.h"
#include "datacache/imdlcache.h"
#include "activitylist.h"
#include "particle_parse.h"
#include "bot/shared_util.h"
#include "vprof.h"
#include "ai_basenpc.h"	// for cai_basenpc::getactivityname().  why isn't this somewhere non-ai-specific?
#include "cs_gamerules.h" // for entityplacementtest
#include "terrorammodef.h"
#include "l4d_gamestats.h"
#include "mapinfo.h"

#include "weapons/terrorweapon.h"
#include "effects/inferno.h"
#include "weapons/terrormeleeweapon.h"

#include "dt_utlvector_send.h"

#include "director_session.h"
#include "director_survival.h"
#include "director_challenge.h"

#include "ieffects.h"
#include "func_elevator.h"

#include "terrorgamerules.h"
#include "l4d_sendprop_priorities.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma warning( disable : 4355 )			// warning 'this' used in base member initializer list - we're using it safely

ConVar ZombieNoCull( "z_no_cull", "0", FCVAR_CHEAT, "If nonzero, the Director will not cull common infected" );
ConVar ZombieMuteInfected( "z_mute_infected", "0", FCVAR_CHEAT, "If nonzero, common infected will not growl, yell, etc" );
ConVar ZombieDebugInfectedServerAnim( "z_debug_infected_server_anim", "0" );
ConVar ZombieInvulnerability( "z_infected_invuln", "0", FCVAR_CHEAT );
ConVar ZombieMaxNeighborRange( "z_max_neighbor_range", "200", FCVAR_CHEAT, "Max range for neighbor collection for avoidance" );
ConVar ZombieDebugNeighbors( "z_debug_neighbors", "0", FCVAR_CHEAT );

ConVar z_skip_wounds( "z_skip_wounds", "0", FCVAR_RELEASE );

ConVar z_gib_explosion_force_factor( "z_gib_explosion_force_factor", "0.1", FCVAR_CHEAT );
ConVar z_gib_force_factor( "z_gib_force_factor", "10.0", FCVAR_CHEAT );

// This tells us how many wanderers in the world refuse to be sacrificed when the count
// gets too high or when a mob is trying to spawn. This is only for use in cases where
// we allow wanderers everywhere. NOTE: This temporarily inflates the maximum number
// of common infected allowed in the world, which can be bad! (sjb)
ConVar z_reserved_wanderers( "z_reserved_wanderers", "0", FCVAR_CHEAT );

extern ConVar ZombiePopulation;
extern ConVar MixDynamicCullMaxCIEmitters;
extern ConVar MixDynamicMaxCIEmitters;
extern ConVar z_infected_damage_cutouts;

extern bool IsInCommentaryMode( void );

//-----------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( infected, Infected );
PRECACHE_REGISTER( infected );


//--------------------------------------------------------------------------------------------------------
CInfectedAnimationLayer::CInfectedAnimationLayer() :
		m_nSequence( 0 ),
		m_flStartTime( 0 ),
		m_nOrder( ( int ) Infected::MAX_CLIENT_ANIMATED_LAYERS ), // these are necessary to prevent network vars from accessing un-initted vars
		m_bLooping( false ),
		m_flCycle( 0.0f )
{
	Reset();
}


//--------------------------------------------------------------------------------------------------------
void CInfectedAnimationLayer::Reset( void )
{
	m_nSequence = 0;
	m_flStartTime = 0.0f;
	m_nOrder = ( int ) Infected::MAX_CLIENT_ANIMATED_LAYERS;
	m_bLooping = false;
	m_flCycle = 0.0f;
}



//--------------------------------------------------------------------------------------------------------
void CInfectedAnimationLayer::Update( CBaseAnimating *owner, CAnimationLayer *sourceLayer, int layerIndex )
{
	if ( !sourceLayer->IsActive() || sourceLayer->m_nOrder == CBaseAnimatingOverlay::MAX_OVERLAYS )
	{
		m_nOrder = ( int ) Infected::MAX_CLIENT_ANIMATED_LAYERS;
		return;
	}

	bool start = m_nSequence != sourceLayer->m_nSequence || m_bLooping != sourceLayer->m_bLooping || ( m_nOrder == CBaseAnimatingOverlay::MAX_OVERLAYS ) != ( sourceLayer->m_nOrder == CBaseAnimatingOverlay::MAX_OVERLAYS );
	if ( !start && !m_bLooping && m_flCycle > sourceLayer->m_flCycle )
	{
		start = true;
	}

	if ( start )
	{
		m_nSequence = sourceLayer->m_nSequence;
		m_nOrder = sourceLayer->m_nOrder;
		m_bLooping = sourceLayer->m_bLooping;
		m_flStartTime = gpGlobals->curtime;
	}

	m_flCycle = sourceLayer->m_flCycle;
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_debug_infected_anim_report, "Prints the server's layer info for the specified infected", FCVAR_CHEAT )
{
	CBasePlayer *player = UTIL_GetCommandClient();
	int entindex = ( args.ArgC() > 1 ) ? atoi( args[1] ) : 0;
	edict_t *edict = INDEXENT( entindex );
	if ( edict && !edict->IsFree() )
	{
		Infected *infected = dynamic_cast< Infected * >( GetContainingEntity( edict ) );
		if ( infected )
		{
			infected->ReportAnimationState( player );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_debug_path_stress_test, "Stress-tests Path::Compute() on an Infected. Optional argument is number of times to invoke Compute()", FCVAR_CHEAT )
{
	Infected *infected = dynamic_cast< Infected * >( gEntList.FindEntityByClassname( NULL, "infected" ) );

	int count = ( args.ArgC() > 1 ) ? atoi( args[1] ) : 1000;

	if ( infected )
	{
		Path path;
		Vector goal;
		InfectedPathCost cost( infected );

		// Get the world's extent
		CWorld *world = GetWorldEntity();
		if ( !world )
			return;

		Extent worldExtent;
		world->GetWorldBounds( worldExtent.lo, worldExtent.hi );

		VPROF_BUDGET( "z_debug_path_stress_test", "z_debug_path_stress_test" );

		for ( int i = 0; i < count; ++i )
		{
			goal.x = RandomFloat( worldExtent.lo.x, worldExtent.hi.x );
			goal.y = RandomFloat( worldExtent.lo.y, worldExtent.hi.y );
			goal.z = RandomFloat( worldExtent.lo.z, worldExtent.hi.z );

			path.Compute( infected, goal, cost );
		}
	}
}


#define ORDER_BITS			4
#define WEIGHT_BITS			8

BEGIN_SEND_TABLE_NOBASE( CInfectedAnimationLayer, DT_InfectedAnimationLayer )
SendPropInt		( SENDINFO( m_nSequence ),		ANIMATION_SEQUENCE_BITS, SPROP_UNSIGNED ),
SendPropFloat	( SENDINFO( m_flStartTime ),	0,						SPROP_NOSCALE ),
SendPropInt		( SENDINFO( m_nOrder ),		ORDER_BITS,				SPROP_UNSIGNED ),
SendPropBool	( SENDINFO( m_bLooping ) ),
END_SEND_TABLE()

void SendProxy_CropFlagsToPlayerFlagBitsLength( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );
void SendProxy_InfectedAngle( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

IMPLEMENT_SERVERCLASS_ST( Infected, DT_Infected )

//--------------------------------------------------------------------------------------------------------
// TERROR: datatable reduction
// reduce data sent for m_flPoseParameter/overlay_vars etc
#ifdef INFECTED_CLIENT_SIDE_ANIMATION
SendPropExclude( "DT_BaseAnimatingOverlay", "overlay_vars" ),
SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
SendPropExclude( "DT_BaseAnimating", "m_flPlaybackRate" ),
SendPropExclude( "DT_BaseAnimating", "serveranimdata" ),
SendPropFloat( SENDINFO( m_sequenceStartTime ) ),
SendPropInt( SENDINFO( m_nWaterLevel ),	2, SPROP_UNSIGNED ),
SendPropInt( SENDINFO( m_fFlags ), PLAYER_FLAG_BITS, SPROP_UNSIGNED | SPROP_CHANGES_OFTEN, SendProxy_CropFlagsToPlayerFlagBitsLength ),
SendPropEHandle( SENDINFO( m_clientLookatTarget ) ),
SendPropFloat( SENDINFO( m_clientLeanYaw ), 8, SPROP_CHANGES_OFTEN, -90.0f, 90.0f, SendProxy_FloatToFloat, SENDPROP_CLIENTLEANYAW_PRIORITY ),

SendPropUtlVector(
    SENDINFO_UTLVECTOR( m_clientAnimatedOverlay ),
    Infected::MAX_CLIENT_ANIMATED_LAYERS, // max elements
    SendPropDataTable( NULL, 0, &REFERENCE_SEND_TABLE( DT_InfectedAnimationLayer ) )  ),
#endif // INFECTED_CLIENT_SIDE_ANIMATION

SendPropExclude( "DT_BaseAnimating", "m_nResetEventsParity" ),
SendPropExclude( "DT_BaseAnimating", "m_nMuzzleFlashParity" ),
SendPropExclude( "DT_BaseFlex", "m_flexWeight" ),
SendPropExclude( "DT_BaseFlex", "m_blinktoggle" ),

SendPropExclude( "DT_BaseEntity", "m_nRenderMode" ),
SendPropExclude( "DT_BaseEntity", "m_fEffects" ),
SendPropExclude( "DT_BaseEntity", "m_flElasticity" ),
SendPropExclude( "DT_BaseEntity", "m_flShadowCastDistance" ),
SendPropExclude( "DT_BaseEntity", "m_hOwnerEntity" ),
SendPropExclude( "DT_BaseEntity", "m_hMoveParent" ),
SendPropExclude( "DT_BaseEntity", "m_iParentAttachment" ),
SendPropExclude( "DT_BaseEntity", "m_MoveType" ),
SendPropExclude( "DT_BaseEntity", "m_MoveCollide" ),
SendPropExclude( "DT_BaseEntity", "m_iTextureFrameIndex" ),
SendPropExclude( "DT_BaseEntity", "predictable_id" ),
SendPropExclude( "DT_BaseEntity", "m_bAlternateSorting" ),
SendPropExclude( "DT_BaseEntity", "m_angRotation" ),

SendPropExclude( "DT_BaseAnimating", "m_nHitboxSet" ),
SendPropExclude( "DT_BaseAnimating", "m_hLightingOrigin" ),
SendPropExclude( "DT_BaseAnimating", "m_flModelWidthScale" ),
SendPropExclude( "DT_BaseAnimating", "m_fadeMinDist" ),
SendPropExclude( "DT_BaseAnimating", "m_fadeMaxDist" ),
SendPropExclude( "DT_BaseAnimating", "m_flFadeScale" ),

SendPropExclude( "DT_BaseCombatCharacter", "bcc_localdata" ),
SendPropExclude( "DT_BaseCombatCharacter", "m_hActiveWeapon" ),
//--------------------------------------------------------------------------------------------------------

// Low-precision origin is sufficient for us, and will be smoothed out by interpolation
// Also seperate out Z since it doesn't change often
SendPropExclude ( "DT_BaseEntity", "m_vecOrigin" ),
SendPropVectorXY( SENDINFO( m_vecOrigin ), 				 CELL_BASEENTITY_ORIGIN_CELL_BITS, SPROP_CELL_COORD_LOWPRECISION | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, CBaseEntity::SendProxy_CellOriginXY, SENDPROP_INFECTED_ORIGINXY_PRIORITY ),
SendPropFloat   ( SENDINFO_VECTORELEM( m_vecOrigin, 2 ), CELL_BASEENTITY_ORIGIN_CELL_BITS, SPROP_CELL_COORD_LOWPRECISION | SPROP_CHANGES_OFTEN, 0.0f, HIGH_DEFAULT, CBaseEntity::SendProxy_CellOriginZ, SENDPROP_INFECTED_ORIGINZ_PRIORITY ),

// Break up angRotation
SendPropAngle( SENDINFO_VECTORELEM( m_angRotation, 0 ), 8, 0, SendProxy_InfectedAngle ),
SendPropAngle( SENDINFO_VECTORELEM( m_angRotation, 1 ), 8, SPROP_CHANGES_OFTEN, SendProxy_InfectedAngle, SENDPROP_INFECTED_ROTATION_Y_PRIORITY ),
SendPropAngle( SENDINFO_VECTORELEM( m_angRotation, 2 ), 8, 0, SendProxy_InfectedAngle ),

SendPropVector( SENDINFO( m_gibbedLimbForce ), -1, SPROP_NOSCALE ),
SendPropInt( SENDINFO( m_originalBody ), ANIMATION_BODY_BITS ),
SendPropBool( SENDINFO( m_mobRush ) ),
SendPropBool( SENDINFO( m_bIsBurning ) ),
SendPropInt( SENDINFO( m_iRequestedWound1 ) ),
SendPropInt( SENDINFO( m_iRequestedWound2 ) ),
SendPropInt( SENDINFO( m_nFallenFlags) ),

END_SEND_TABLE()

//--------------------------------------------------------------------------------------------------------
void Infected::SetClientLookatTarget( CBaseEntity *entity )
{
	m_clientLookatTarget = entity;
}


//--------------------------------------------------------------------------------------------------------
void Infected::SetClientLeanYaw( float yaw )
{
	m_clientLeanYaw = yaw;
}


//--------------------------------------------------------------------------------------------------------
// Send debugging info to the specified player
void Infected::ReportAnimationState( CBasePlayer *player )
{
	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return;

	CFmtStr str;
	UTIL_MessageText( player, str.sprintf( "%f: Infected %d(%s): main sequence is %d\n",
	                                       gpGlobals->curtime, entindex(), hdr->pszName(), GetSequence() ) );

	for ( int i = 0; i < m_clientAnimatedOverlay.Count(); ++i )
	{
		int sequence = m_clientAnimatedOverlay[i].m_nSequence;
		Activity activity = GetSequenceActivity( sequence );
		const char *activityName = CAI_BaseNPC::GetActivityName( activity );
		UTIL_MessageText( player, str.sprintf( "layer %d: sequence %d(%s), start time %f, order %d, looping %d\n",
		                                       i, sequence, activityName,
		                                       m_clientAnimatedOverlay[i].m_flStartTime.Get(),
		                                       m_clientAnimatedOverlay[i].m_nOrder.Get(), m_clientAnimatedOverlay[i].m_bLooping.Get() ) );
	}
}


//--------------------------------------------------------------------------------------------------------
void Infected::OnSequenceSet( int nOldSequence )
{
	m_sequenceStartTime = gpGlobals->curtime;
}

static CUtlVector< const char * > CommonInfectedModels;
static CUtlVector< const char * > LowViolenceInfectedModels;

extern ConVar ZombieDebug;
extern ConVar ZombieHealth;
extern ConVar ZombieShotgunBonusDamageRange;
extern ConVar ZombieShotgunBonusDamageMultiplier;
extern ConVar ZombieAvoidTeammates;

ConVar ZombieExpressions( "z_expressions", "1", FCVAR_CHEAT );
ConVar ZombieDebugPopulation( "z_debug_population", "0", FCVAR_CHEAT );

static Activity ACT_EXP_IDLE = ACT_INVALID;
static Activity ACT_EXP_ANGRY = ACT_INVALID;


//--------------------------------------------------------------------------------------------------------
extern CBaseEntity *FindPickerEntityClass( CBasePlayer *pPlayer, char *classname );
Infected *FindInfectedPickerEntity( CBasePlayer *player )
{
	if ( !player )
		return NULL;

	CBaseEntity *pEntity = FindPickerEntityClass( player, "infected" );
	if ( !pEntity )
		return NULL;

	return pEntity->MyInfectedPointer();
}


//--------------------------------------------------------------------------------------------------------
void IncrementInfectedBodyGroup( Infected *infected, const char *bodyGroupName )
{
	if ( !infected || !bodyGroupName )
		return;

	MDLCACHE_CRITICAL_SECTION();
	int bodyGroup = infected->FindBodygroupByName( bodyGroupName );
	if ( bodyGroup < 0 || bodyGroup >= infected->GetNumBodyGroups() )
		return;

	int current = infected->GetBodygroup( bodyGroup );
	int count = infected->GetBodygroupCount( bodyGroup );

	current = ( current + 1 ) % count;

	infected->SetBodygroup( bodyGroup, current );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_increment_head, "Switch to next head bodygroup", FCVAR_CHEAT )
{
	IncrementInfectedBodyGroup( FindInfectedPickerEntity( UTIL_GetCommandClient() ), "Head" );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_increment_upper, "Switch to next upper body bodygroup", FCVAR_CHEAT )
{
	IncrementInfectedBodyGroup( FindInfectedPickerEntity( UTIL_GetCommandClient() ), "UpperBody" );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_increment_lower, "Switch to next lower body bodygroup", FCVAR_CHEAT )
{
	IncrementInfectedBodyGroup( FindInfectedPickerEntity( UTIL_GetCommandClient() ), "LowerBody" );
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_increment_skin, "Switch to next skin", FCVAR_CHEAT )
{
	Infected *infected = FindInfectedPickerEntity( UTIL_GetCommandClient() );
	if ( !infected )
		return;

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pHdr = infected->GetModelPtr();
	if ( !pHdr )
		return;

	int skin = ( infected->GetSkin() + 1 ) % pHdr->numskinfamilies();
	infected->m_nSkin = skin;
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_decals, "Splat decals on all infected", FCVAR_CHEAT )
{
	// Iterate over all entities, looking for infected.
	int nCount = 0;
	Infected **ppTemp = ( Infected** )stackalloc( 128 * sizeof( Infected* ) );
	Infected *pInf = gEntList.NextEntByClass( ( Infected * )NULL );
	for ( ; pInf; pInf = gEntList.NextEntByClass( pInf ) )
	{
		ppTemp[nCount++] = pInf;
	}

	if ( nCount < 1 )
	{
		Msg( "No infected to decal.\n" );
	}

	int nHit = 0;
	while ( nHit < 25 )
	{
		int i = RandomInt( 0, nCount - 1 );
		pInf = ppTemp[i];

		if ( pInf )
		{
			Vector vecMins, vecMaxs;
			pInf->CollisionProp()->WorldSpaceAABB( &vecMins, &vecMaxs );

			Vector vecPoint;
			vecPoint.x = RandomFloat( vecMins.x, vecMaxs.x );
			vecPoint.y = RandomFloat( vecMins.y, vecMaxs.y );
			vecPoint.z = RandomFloat( vecMins.z, vecMaxs.z );

			QAngle dir;
			dir.Random( -90, 90 );
			Vector vecDir;
			AngleVectors( dir, &vecDir );

			Vector vecStart;
			Vector vecEnd;
			VectorMA( vecPoint, -300.0f, vecDir, vecStart );
			VectorMA( vecStart, 600.0f, vecDir, vecEnd );

			Ray_t ray;
			trace_t tr;
			ray.Init( vecStart, vecEnd );
			enginetrace->ClipRayToCollideable( ray, MASK_ALL, pInf->CollisionProp(), &tr );
			if ( tr.fraction == 1.0f )
				continue;

			UTIL_ImpactTrace( &tr, DMG_BLAST );
		}
		++nHit;
	}

	Msg( "%d decals painted on %d zombies.\n", nHit, nCount );
}


//-----------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_add, "Add an Infected - optional x y z arguments for world position to add them", FCVAR_CHEAT )
{
	CBasePlayer *player = UTIL_GetCommandClient();
	if ( !player )
	{
		return;
	}

	Vector forward;
	player->EyeVectors( &forward );

	Vector vecInfectedOrigin;
	bool bOverrideOrigin = ( args.ArgC() >= 4 );
	if ( bOverrideOrigin )
	{
		vecInfectedOrigin.x = atof( args[1] );
		vecInfectedOrigin.y = atof( args[2] );
		vecInfectedOrigin.z = atof( args[3] );
	}
	else
	{
		trace_t result;
		UTIL_TraceLine( player->EyePosition(), player->EyePosition() + 999999.9f * forward, MASK_L4D_VISION, player, COLLISION_GROUP_NONE, &result );
		if ( !result.DidHit() )
		{
			return;
		}
		vecInfectedOrigin = result.endpos;
	}
	CBaseEntity *bot = CreateEntityByName( "infected" );
	if ( bot )
	{
		Vector forward = player->GetAbsOrigin() - vecInfectedOrigin;
		forward.NormalizeInPlace();

		QAngle angles;
		VectorAngles( forward, angles );

		bot->SetAbsAngles( angles );
		bot->SetAbsOrigin( vecInfectedOrigin + Vector( 0, 0, 10.0f ) );

		// Set up some bounds and find a clear place to spawn
		Vector mins( -13, -13, 0 );
		Vector maxs( 13, 13, 68 );
		bot->SetCollisionBounds( mins, maxs );
		if ( !bOverrideOrigin )
		{
			EntityPlacementTest( bot, bot->GetAbsOrigin(), vecInfectedOrigin, true );
		}
		bot->SetAbsOrigin( vecInfectedOrigin );

		DispatchSpawn( bot );
	}
}


//--------------------------------------------------------------------------------------------------------
void PrecacheInfectedFromPlace( CBaseAnimating *entity, const char *placeName, KeyValues *populationData, CUtlVector< const char * > *modelPaths, CUtlVector< const char * > *lowViolenceModelPaths )
{
	KeyValues *areaPopulation = populationData->FindKey( placeName, false );
	if ( !areaPopulation )
	{
		areaPopulation = populationData->FindKey( ZombiePopulation.GetString(), false );
	}

	if ( !areaPopulation || !modelPaths )
	{
		Msg( "No area population for %s\n", ZombiePopulation.GetString() );
		return;
	}

	const char *commonPrefix = "common";
	KeyValues *modelKey = areaPopulation->GetFirstSubKey();
	while ( modelKey )
	{
		const char *modelBaseName = modelKey->GetName();
		if ( Q_strnicmp( modelBaseName, commonPrefix, strlen( commonPrefix ) ) != 0 )
		{
			modelKey = modelKey->GetNextKey();
			continue;
		}

		CFmtStr targetModelName( "models/infected/%s.mdl", modelBaseName );

		bool duplicate = false;
		for ( int i = 0; i < modelPaths->Count(); ++i )
		{
			const char *precachedModelName = ( *modelPaths )[i];
			if ( FStrEq( precachedModelName, targetModelName ) )
			{
				duplicate = true;
				break;
			}
		}

		if ( duplicate )
		{
			modelKey = modelKey->GetNextKey();
			continue;
		}

		entity->PrecacheModel( targetModelName.Access() );
		modelPaths->AddToTail( CloneString( targetModelName.Access() ) );
		if ( TheDirector->IsInfectedModelAllowedInLowViolence( modelBaseName ) )
		{
			lowViolenceModelPaths->AddToTail( CloneString( targetModelName.Access() ) );
		}
		modelKey = modelKey->GetNextKey();
	}
}


//--------------------------------------------------------------------------------------------------------
void PrecacheInfectedModels( CBaseAnimating *entity, CUtlVector< const char * > *modelPaths, CUtlVector< const char * > *lowViolenceModelPaths )
{
	VPROF_BUDGET( "PrecacheInfectedModels", "ZOMBIE" );

	bool hasUnnamedPlaces = false;
	ZombiePopulation.Revert();
	const CUtlVector< Place > *places = TheNavMesh->GetPlacesFromNavFile( &hasUnnamedPlaces );
	KeyValues *data = TheDirector->GetPopulationData();
	if ( !data )
	{
		Msg( "Failed to get population data\n" );
		return;
	}

	if ( hasUnnamedPlaces || !places || places->Count() == 0 )
	{
		PrecacheInfectedFromPlace( entity, ZombiePopulation.GetString(), data, modelPaths, lowViolenceModelPaths );
	}

	if ( !places )
	{
		return;
	}

	for ( int placeIndex = 0; placeIndex < places->Count(); ++placeIndex )
	{
		const char *placeName = TheNavMesh->PlaceToName( ( *places )[placeIndex] );
		PrecacheInfectedFromPlace( entity, placeName, data, modelPaths, lowViolenceModelPaths );
	}

	// Special-case Jimmy Gibbs, who is elusive but always theoretically available
	if ( TheZombieManager->IsValidMapForJimmy() )
	{
		entity->PrecacheModel( "models/infected/common_male_jimmy.mdl" );
		modelPaths->AddToTail( CloneString( "models/infected/common_male_jimmy.mdl" ) );
		lowViolenceModelPaths->AddToTail( CloneString( "models/infected/common_male_jimmy.mdl" ) );
	}
}

ConVar z_forcezombiemodel( "z_forcezombiemodel", "0", FCVAR_CHEAT, "remove variability in infected models and instead use the specified model from z_zombieforcemodelname" );
ConVar z_forcezombiemodelname( "z_forcezombiemodelname", "common_male01", FCVAR_CHEAT, "base name for the model from the models/infected directory to use for all infected if z_forcezombiemodel is set." );

extern const bool z_jimmy_time;
const float z_jimmy_spawn_chance = 33.0f;


//----------------------------------------------------------------------------------------------------------
const char *SelectModelByPopulation( const char *area, CUtlVector< const char * >& modelPaths )
{
	if ( modelPaths.Count() <= 0 )
	{
		Assert( !"SelectModelByPopulation: No model paths found for common population\n" );
		return NULL;
	}

	// Check for JIMMY TIME
	if ( TerrorGameRules()->IsCoopMode() && TheZombieManager->IsItJimmyTime() && !TheZombieManager->HasSpawnedJimmy() && TheZombieManager->IsValidMapForJimmy() )
	{
		TheZombieManager->SetJimmySpawned( true );

		// The convar always spawns jimmy, but otherwise there's only a chance that he'll show up.
		if ( z_jimmy_time || ( RandomFloat( 0.0, 100.0f ) < z_jimmy_spawn_chance ) )
		{
			return "models/infected/common_male_jimmy.mdl";
		}
	}

	// @TODO: Keyvalues to spawn, yuck [6/29/2009 tom]
	KeyValues *data = TheDirector->GetPopulationData();
	if ( !data )
	{
		if ( modelPaths.Count() )
		{
			if ( ZombieDebugPopulation.GetBool() )
			{
				Warning( "spawning a random zombie without population data\n" );
			}
			int index = RandomInt( 0, modelPaths.Count() - 1 );
			return modelPaths[index];
		}
		else
		{
			return NULL;
		}
	}

	KeyValues *areaPopulation = NULL;
	
	if ( TheZombieManager->GetCommonInfectedSpawnDirective() == ZombieManager::DIRECTIVE_MOB_RUSH )
	{
		areaPopulation = data->FindKey( CFmtStr( "%s_mob", area), false );
	}
	if ( !areaPopulation )
	{
		areaPopulation = data->FindKey( area, false );
		if ( !areaPopulation )
		{
			areaPopulation = data->FindKey( ZombiePopulation.GetString(), false );
		}
	}

	if ( !areaPopulation )
	{
		if ( ZombieDebugPopulation.GetBool() )
		{
			Warning( "spawning a random zombie in unpopulated area '%s'\n", area );
		}
		int index = RandomInt( 0, modelPaths.Count() - 1 );
		return modelPaths[index];
	}

	int currentPercent = 0;
	int targetPercent = RandomInt( 1, 100 );
	KeyValues *modelKey = areaPopulation->GetFirstSubKey();
	while ( modelKey )
	{
		int modelPercent = modelKey->GetInt();
		if ( currentPercent + modelPercent >= targetPercent )
		{
			const char *modelBaseName = modelKey->GetName();
			if ( z_forcezombiemodel.GetBool() )
			{
				modelBaseName = z_forcezombiemodelname.GetString();
			}
			CFmtStr targetModelName( "models/infected/%s.mdl", modelBaseName );
			for ( int i = 0; i < modelPaths.Count(); ++i )
			{
				// make sure the model exists, and find the permanent string
				const char *modelName = modelPaths[i];
				if ( FStrEq( modelName, targetModelName ) )
				{
					if ( ZombieDebugPopulation.GetBool() )
					{
						Msg( "spawning %s in %s, %d%%\n", modelBaseName, area, targetPercent );
					}
					return modelName;
				}
			}
		}

		currentPercent += modelPercent;
		modelKey = modelKey->GetNextKey();
	}

	if ( ZombieDebugPopulation.GetBool() )
	{
		Warning( "spawning a random zombie in area '%s' - %d%% < 100%%?\n", area, currentPercent );
	}
	int index = RandomInt( 0, modelPaths.Count() - 1 );
	return modelPaths[index];
}


//----------------------------------------------------------------------------------------------------------
Infected::Infected( void )
{
	SetBloodColor( BLOOD_COLOR_RED );
	m_visibleToSurvivorTimer.Invalidate();

	m_nInfectedFlags = INFECTED_FLAGS_NONE;
	m_nFallenFlags = FALLEN_FLAGS_NONE;

	m_locomotor = NULL;
	m_body = NULL;
	m_think = NULL;
	m_vision = NULL;
	m_isAmbushVictim = false;

	m_burningTimer.Invalidate();

	m_climbingPreference = RandomFloat( 0.0f, 1.0f );

	m_isDying = false;

	m_lastHitGroupFrame = 0;

	m_iRequestedWound1 = -1;
	m_iRequestedWound2 = -1;

	for( int i = 0 ; i < NUM_SURVIVOR_CHARACTERS ; i++ )
	{
		m_ignoreSurvivorTimer[ i ].Invalidate();
	}

#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	UseClientSideAnimation();

	m_clientAnimatedOverlay.SetSize( Infected::MAX_CLIENT_ANIMATED_LAYERS );
	SetNumAnimOverlays( Infected::MAX_CLIENT_ANIMATED_LAYERS );

	for ( int i = 0; i < m_clientAnimatedOverlay.Count(); ++i )
	{
		m_clientAnimatedOverlay[i].Reset();
	}
#endif // INFECTED_CLIENT_SIDE_ANIMATION

	m_clientLookatTarget.Set( NULL );
	m_clientLeanYaw = 0.0f;

	m_bDecapitated = false;
	m_bDontDoBashSideEffects = false;
}


//----------------------------------------------------------------------------------------------------------
Infected::~Infected()
{
	if ( m_locomotor )
		delete m_locomotor;

	if ( m_body )
		delete m_body;

	if ( m_think )
		delete m_think;

	if ( m_vision )
		delete m_vision;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Instantiate this bot's unique components
 */
void Infected::CreateComponents( void )
{
	if ( m_locomotor == NULL )
	{
		m_locomotor = new ZombieBotLocomotion( this );
	}

	if ( m_body == NULL )
	{
		m_body = new ZombieBotBody( this );
	}

	if ( m_think == NULL )
	{
		m_think = new InfectedIntention( this );
	}

	if ( m_vision == NULL )
	{
		m_vision = new ZombieBotVision( this );
	}
}


//--------------------------------------------------------------------------------------------------------
Class_T Infected::Classify( void )
{
	return CLASS_ZOMBIE;
}

void Infected::Upkeep()
{
	BaseClass::Upkeep();

	// When we are standing on a moving elevator, update position on every tick, instead of every 0.1 seconds, this fixes
	//  jittery animations due to elevator moving infected at different interval than bot AI, which causes apparent
	//  velocity to oscillate and causes animations to freak out
	CBaseEntity *ground = GetGroundEntity();
	if ( ground && ground->IsElevator() )
	{
		CFuncElevator *pElevator = assert_cast< CFuncElevator * >( ground );
		if ( pElevator && pElevator->IsMoving() )
		{
			FlagForUpdate();
		}
	}
}
//----------------------------------------------------------------------------------------------------------
void Infected::Update( void )
{
	VPROF_BUDGET( "Infected::Update", "NextBot" );

	BaseClass::Update();

	if ( ZombieDebug.GetBool() )
	{
		DrawInfectedDebug();
	}

	CheckSurvivorVisibility();
	CheckActiveSet();
	UpdateNeighbors();

#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	UpdateClientAnimationLayers();
#endif // INFECTED_CLIENT_SIDE_ANIMATION

	if ( !TheDirector->IsBackgroundMap() )
	{
		// If I am a reserved wanderer, do a bit of work to see whether I should relenquish that
		// status and allow myself to be sacrificed if needed. Newly-spawned common infected will
		// become reserved to keep the balance.
		if ( GetReservedWandererStatus() )
		{
			TerrorNavArea *area = ( TerrorNavArea * )GetLastKnownArea();

			if ( !area )
			{
				// Definitely do not remain reserved with an invalid area.
				SetReservedWandererStatus( false );
			}
			else
			{
				LowestFlowDistance lowestFlow;
				ForEachSurvivor( lowestFlow );

				if ( lowestFlow.m_flow > area->GetFlowDistance() )
				{
					// At least one survivor has passed me in the flow, so give up
					// reserved status so that I can be culled, otherwise I'll just
					// remain in whatever closet or side-alley I spawned in forever.
					SetReservedWandererStatus( false );
				}
			}
		}

		// if there are too many common Infected, sacrifice ourselves if we are just wandering out of sight, so long as we are not reserved!
		if ( !ZombieNoCull.GetBool() && IsSacrificeFor( ZOMBIE_NORMAL ) && m_sacrificeTimer.IsElapsed() && GetAliveDuration() > 3.0f && !GetReservedWandererStatus() )
		{
			m_sacrificeTimer.Start( 3.0f );

			int limit = TheDirector->GetCommonInfectedLimit();

			if ( TheDirector->GetTacticalServices()->GetCommonInfectedCount() > limit || TheZombieManager->IsMobWaitingToSpawn() )
			{
				// too many Infected
				if ( !GetBodyInterface()->IsArousal( IBody::INTENSE ) )
				{
					// I'm a wanderer
					TerrorNavArea *area = ( TerrorNavArea * )GetLastKnownArea();
					if ( !area || !area->IsPotentiallyVisibleToSurvivorTeam() )
					{
						if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR ) )
						{
							// I am not visible to the Survivors
							if ( area )
							{
								// respawn me when we can
								area->AddSpawnCount( 1 );
							}

							// sacrifice me
							UTIL_Remove( this );

							return;
						}
					}
				}
			}
		}
	}

	// if we're part of a mob rush, attack!
	if ( IsMobRush() && !GetBodyInterface()->IsArousal( IBody::INTENSE ) )
	{
		// we're not attacking - pick a victim and attack them

		// prefer IT victims
		CBaseCombatCharacter *victim = TheDirector->GetTacticalServices()->GetClosestCharacterWhoIsIT( this );
		if ( !victim )
		{
			if ( TheDirector->IsFinale() || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
			{
				victim = TheDirector->GetTacticalServices()->GetRandomSurvivor();
			}
			else
			{
				if ( IsInCommentaryMode() )
				{
					//variant of TheDirector->GetTacticalServices()->GetHighestFlowSurvivor() that excludes human players
					HighestFlowDistance highFlow( TEAM_SURVIVOR );
					ForEachSurvivorBot( highFlow );
					victim = highFlow.m_player ? highFlow.m_player : TheDirector->GetTacticalServices()->GetRandomSurvivor();
				}
				else
				{
					victim = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
				}
			}
		}

		if ( victim )
		{
			OnCommandAttack( victim );
		}
	}

	if( IsAmbientMob() )
	{
		CBaseEntity *pGoal = gEntList.FindEntityByClassnameNearest( "info_ambient_mob_start", GetAbsOrigin(), MAX_COORD_FLOAT );
		if( pGoal != NULL )
		{
			// Using this starting point, find the goal.
			CBaseEntity *pSearch = NULL;
			do 
			{
				pSearch = gEntList.FindEntityByClassname( pSearch, "info_ambient_mob_end" );

				if( pSearch == NULL )
				{
					Msg("ERROR - Could not find any ambient mob destination ents!\n" );
				}
				else
				{
					if( pSearch->GetEntityName() == pGoal->GetEntityName() )
					{
						break;
					}
				}

			} while ( pSearch != NULL );
			m_ambientMob = false;
			OnCommandApproach( pSearch );
		}
	}
}

ConVar z_randombodygroups( "z_randombodygroups", "1", FCVAR_CHEAT, "Set to zero to disable random body groups on infected" );
ConVar z_randomskins( "z_randomskins", "1", FCVAR_CHEAT, "Set to zero to disable random skins on infected" );

//--------------------------------------------------------------------------------------------------------
void Infected::UpdateClientAnimationLayers( void )
{
	for ( int i = 0; i < MAX_CLIENT_ANIMATED_LAYERS; ++i )
	{
		CAnimationLayer *layer = GetAnimOverlay( i );
		if ( !layer )
		{
			continue;
		}

		m_clientAnimatedOverlay[i].Update( this, layer, i );
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Build set of all neighbor Infected within ZombieMaxNeighborRange
 */
class CollectNeighbors
{
public:
	CollectNeighbors( Infected *me )
	{
		m_me = me;
		m_rangeSqr = Square( ZombieMaxNeighborRange.GetFloat() );
		m_vecAbsOrigin = m_me->GetEntity()->GetAbsOrigin();
		m_me->ClearNeighbors();
	}

	bool operator() ( CBaseCombatCharacter *actor )
	{
		Infected *zombie = actor->MyInfectedPointer();

		if ( zombie && !m_me->IsSelf( zombie ) )
		{
			if ( zombie->GetAbsOrigin().DistToSqr( m_vecAbsOrigin ) < m_rangeSqr )
			{
				// NOTE: Deliberately not doing LOS checks because they aren't
				// necessary for the tasks the neighbor list is used for
				// (currently: ZombieBotLocomotion::ResolveZombieCollisions and ChaseVictim::AvoidNeighbors)
				m_me->AddNeighbor( zombie );
			}
		}

		return true;
	}

	Infected *m_me;
	Vector m_vecAbsOrigin;
	float m_rangeSqr;
};


//----------------------------------------------------------------------------------------------------------
void Infected::UpdateNeighbors( void )
{
	if ( ZombieDebugNeighbors.GetBool() )
	{
		FOR_EACH_VEC( m_neighbors, it )
		{
			Infected *them = m_neighbors[ it ];

			if ( them )
			{
				NDebugOverlay::HorzArrow( GetAbsOrigin(), them->GetAbsOrigin(), 3.0f, 0, 0, 255, 255, true, 0.1f );
			}
		}
	}

	// throttle neighbor collection
	if ( !m_neighborSearchTimer.IsElapsed() )
	{
		return;
	}

	// randomize a bit to spread out the load
	m_neighborSearchTimer.Start( RandomFloat( 0.5f, 1.0f ) );

	// build set of nearby Infected
	CollectNeighbors neighbors( this );
	TheNextBots().ForEachCombatCharacter( neighbors );
}

color32 const * InfectedRandomColorArray( int *pNumColors )
{
	static color32 s_clrRandom[] =
	{
		// shades of grey
		{ 255, 255, 255, 255 },		//{ 1,	  1,    1   } white
		{ 191, 191, 191, 255 },     // 75% white
		{ 127, 127, 127, 255 },		//{ 0.5,  0.5,  0.5 } 50% white
		{  63,  63,  63, 255 },		//{ 0.25,  0.25,  0.25 } 25% white

		//  zombified colors!
		{ 125, 125, 155, 255 },		// mid blue
		{ 127, 140, 191, 255 },		// blue
		{ 178, 153, 153, 255 },		// red
		{ 127,  89,  89, 255 },		// mid red
		{ 191, 191, 127, 255 },		// yellow
		{ 102,  76,   1, 255 },		// brown
		{ 127, 102,  76, 255 },		// brown 2
		{  38,  76,	 38, 255 },     // dark green
		{  76,  38,	 38, 255 },     // dark red
		{  38,  38,	 76, 255 },     // dark blue

		// marker of array end
		{0, 0, 0, 0}
	};

	if ( pNumColors )
	{
		*pNumColors = ARRAYSIZE( s_clrRandom ) - 1;
	}

	return s_clrRandom;
}


//----------------------------------------------------------------------------------------------------------
void Infected::RandomizeColor( void )
{
	int numColors;
	color32 const *clrRandom = InfectedRandomColorArray( &numColors );

	int index = random->RandomInt( 0, numColors - 1 );
	m_clrRender.Set( clrRandom[ index ] );
}


ConVar sv_infected_scale_min( "sv_infected_scale_min", "1" ), sv_infected_scale_max( "sv_infected_scale_max", "1" );

ConVar sv_infected_ceda_vomitjar_probability( "sv_infected_ceda_vomitjar_probability", "0.1", FCVAR_CHEAT );
ConVar sv_infected_riot_control_tonfa_probability( "sv_infected_riot_control_tonfa_probability", "0.15", FCVAR_CHEAT );
ConVar sv_fallen_survivor_health_multiplier( "sv_fallen_survivor_health_multiplier", "20.0", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------------------
void Infected::Spawn( void )
{
	if ( IsExternalArtBuild() )
	{
		return;
	}

	// create our components
	CreateComponents();

	// Pick a model based on our spawn area's population ---------------------
	const char *areaName = ZombiePopulation.GetString();

	CNavArea *area = TheNavMesh->GetNavArea( GetPosition() );
	if ( area )
	{
		Place p = area->GetPlace();
		if ( p != UNDEFINED_PLACE )
		{
			areaName = TheNavMesh->PlaceToName( p );
		}
	}

	// If our model is already set, don't change it
	const char *modelName = NULL;
	if ( GetModelIndex() <= 0 )
	{
		modelName = SelectModelByPopulation( areaName, TheDirector->GetSessionManager()->AreAnyLowViolenceClientsConnected() ? LowViolenceInfectedModels : CommonInfectedModels );
	}
	else
	{
		modelName = STRING( GetModelName() );// NextBot system needs SetModel to happen, even if we have a model
	}
		
	if ( modelName == NULL )
	{
		UTIL_Remove( this );
		return;
	}

	SetModel( modelName );	// need a valid model before BaseClass::Spawn

	if ( GetGender() == GENDER_FALLEN )
	{
		TheZombieManager->OnFallenSurvivorSpawned();	// call this even though we may soon delete them

		if ( !TheZombieManager->IsFallenSurvivorAllowed() )
		{
			UTIL_Remove( this );
			return;
		}
	}

	BaseClass::Spawn();

	SetGlobalFadeScale( 0.0f );
	if ( GetClass() != ZOMBIE_BOOMER ) // <SVM> Hack: boomer is still not capsulized, it's all meshes and can't be scaled as of 2009-02-23
	{
		SetModelScale( RandomFloat( sv_infected_scale_min.GetFloat(), sv_infected_scale_max.GetFloat() ) );
	}

	// We need to bloat the absbox to encompass all the hitboxes
	CollisionProp()->SetSurroundingBoundsType( USE_ROTATION_EXPANDED_SEQUENCE_BOUNDS, NULL, NULL );

	// Zombie health is fixed - damage varies by difficulty level
	// This prevents a single Survivor from being able to take out an entire mob
	// single-handedly, and also makes the varying power of the different weapons
	// apparent.
	m_iHealth = ZombieHealth.GetFloat();
	m_iMaxHealth = ZombieHealth.GetFloat();
	m_takedamage = DAMAGE_YES;
	m_mobRush = false;
	m_bIsBurning = false;
	m_ambientMob = false;

	// Pick a random skin ----------------------------------------------------
	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pHdr = GetModelPtr();
	if ( pHdr && z_randomskins.GetBool() )
	{
		if ( z_infected_damage_cutouts.GetBool() )
		{
			// With damage cutouts enabled, skins will always be A, A*, B, B*, C, C*, where * are
			// versions with the cutouts enabled.  Additionally, every other set (A and B, C and D) 
			// are paired such that B is the burnt version of A, D is the burnt version of C, etc.  
			//
			// So we want to randomly select from every fourth skin.
			m_nSkin = RandomInt( 0, ( pHdr->numskinfamilies() - 1 ) / 4 ) * 4;
		}
		else
		{
			RandomInt( 0, pHdr->numskinfamilies() - 1 );
		}
	}


	// Randomize our body groups ---------------------------------------------
	CUtlVector< const char * > groups;

	groups.AddToTail( "Head" );
	if ( z_randombodygroups.GetBool() )
	{
		RandomizeBodygroups( groups );
	}

	groups.RemoveAll();
	groups.AddToTail( "UpperBody" );
	if ( z_randombodygroups.GetBool() )
	{
		RandomizeBodygroups( groups );
	}

	groups.RemoveAll();
	groups.AddToTail( "LowerBody" );
	if ( z_randombodygroups.GetBool() )
	{
		RandomizeBodygroups( groups );
	}

	RandomizeColor();

	// things should not walk on us
	SetAIWalkable( false );

	ChangeTeam( TEAM_ZOMBIE );

	m_isInActiveSet = false;

	// Clear out any anim layers in case we set something early
	for ( int i = 0; i < MAX_CLIENT_ANIMATED_LAYERS; ++i )
	{
		CAnimationLayer *layer = GetAnimOverlay( i );
		if ( layer )
		{
			layer->Init( this );
		}
	}

	// Set our initial expression
	SetIdleBodyGroupVariant( "head", "head" );

	// Store our base bodygroups for low-violence mode
	m_originalBody = m_nBody;

	AddFlag( FL_NPC ); // various things like trigger_hurt can look at this flag.  And yes, it's safe to call on non-CAI_BaseNPC.
	AddFlag( FL_AIMTARGET ); //auto aim should hit us

	m_burningTimer.Invalidate();

	m_lastHitGroupFrame = 0;

	if ( GetClass() == ZOMBIE_NORMAL )
	{
		// Let the director add additional flags
		AddInfectedFlags( TheDirector->GetAdditionalInfectedFlags() );
	}

	if( GetGender() == GENDER_CEDA )
	{
		AddInfectedFlags( INFECTED_FLAG_FIRE_RESISTANT );

		// some chance of holding a vomit jar
		if ( random->RandomFloat( 0.0f, 1.0f ) < sv_infected_ceda_vomitjar_probability.GetFloat() )
		{
			m_nFallenFlags |= CEDAGUY_FLAGS_VOMITJAR;
		}
	}
	else if ( GetGender() == GENDER_CRAWLER )
	{
		AddInfectedFlags( INFECTED_FLAG_CRAWL_MOVE );
	}
	else if ( GetGender() == GENDER_UNDISTRACTABLE )
	{
		AddInfectedFlags( INFECTED_FLAG_UNDISTRACTABLE );
	}
	else if ( GetGender() == GENDER_FALLEN )
	{
		AddInfectedFlags( INFECTED_FLAG_FALLEN );
	}
	else if ( GetGender() == GENDER_RIOT_CONTROL )
	{
		AddInfectedFlags( INFECTED_FLAG_CHEST_PROTECTED );

		if ( random->RandomFloat( 0.0f, 1.0f ) < sv_infected_riot_control_tonfa_probability.GetFloat() )
		{
			m_nFallenFlags |= RIOT_CONTROL_FLAGS_TONFA;
		}
	}
	else if ( GetGender() == GENDER_JIMMY )
	{
		AddInfectedFlags( INFECTED_FLAG_UNDISTRACTABLE );
		AddInfectedFlags( INFECTED_FLAG_FIRE_RESISTANT );

		// Jimmy is one badass mofo
		if( GetDifficulty() > DIFFICULTY_EASY )
		{
			SetMaxHealth( GetMaxHealth() * 20.0f );
			SetHealth( GetMaxHealth() );
		}
	}

	if ( HasInfectedFlags( INFECTED_FLAG_FALLEN ) )
	{	
		// Don't make fallen part of mobs, they always wander
		AddInfectedFlags( INFECTED_FLAG_RESERVED_WANDERER ); 
		AddInfectedFlags( INFECTED_FLAG_FLEE );
		AddInfectedFlags( INFECTED_FLAG_UNDISTRACTABLE );
		AddInfectedFlags( INFECTED_FLAG_FIRE_RESISTANT );

		// Fallen already have massive health, so ignore headshot-only rules
		RemoveInfectedFlags( INFECTED_FLAG_HEADSHOT_ONLY );

		SetMaxHealth( GetMaxHealth() * sv_fallen_survivor_health_multiplier.GetFloat() );
		SetHealth( GetMaxHealth() );

		// Use map item densities to determine probabilities for items that fallen survivors carry.
		// 2.0 seems to be roughly in line with "high density", so we'll correlate that with a 66%
		// chance to spawn the item.
		CMapInfo *pMapInfo = GetMapInfo();

		for ( int i = 0; i < MAX_FALLEN_ITEMS; i++ )
		{
			if ( !TheDirector->GetChallengeMode()->AllowWeaponSpawn( gFallenAttachmentInfo[i].weaponID ) )
				continue;

			switch( gFallenAttachmentInfo[i].weaponID )
			{
			case WEAPON_MOLOTOV:
				m_nFallenFlags |= 1 << i;
				break;

			case WEAPON_PIPE_BOMB:
				if ( pMapInfo->GetPipeBombDensity() > RandomFloat( 0.0f, 3.0f ) )
				{
					m_nFallenFlags |= 1 << i;
				}
				break;

			case WEAPON_FIRST_AID_KIT:
				if ( TheDirector->GetChallengeMode()->TempHealthOnly() )
					break;
				// else, fall through to pills

			case WEAPON_PAIN_PILLS:
				if ( pMapInfo->GetPainPillDensity() > RandomFloat( 0.0f, 3.0f ) && !CTerrorGameRules::HasPlayerControlledZombies() )
				{
					m_nFallenFlags |= 1 << i;
				}
				break;

			default:
				break;
			}
		}
	}

	// Add this flag to all infected when they spawn. We remove it the first
	// time anyone bashes them with an alt-fire.
	AddInfectedFlags( INFECTED_FLAG_NEVER_BEEN_BASHED );

	m_vocalizeTimer.Start( RandomFloat( 1.0f, 2.0f ) );

	if( IsUncommonCommon() && GetGender() != GENDER_RIOT_CONTROL && GetGender() != GENDER_FALLEN )
	{
		// Give uncommons more health, except RIOT guy, who is already hard
		// enough to kill because of his armored frontside.
		if( GetDifficulty() > DIFFICULTY_EASY )
		{
			SetMaxHealth( GetMaxHealth() * 3.0f );
			SetHealth( GetMaxHealth() );
		}
	}

	m_itSource = NULL;
	m_itTimer.Invalidate();
}


//----------------------------------------------------------------------------------------------------------
void Infected::Precache()
{
	if ( IsExternalArtBuild() )
	{
		return;
	}

	BaseClass::Precache();

	// If our max health is nonzero, we've already started spawning in once.  Precaching is moot now.
	if ( m_iMaxHealth != 0 )
	{
		return;
	}

	// Remove old infected model string names
	for ( int i = 0; i < CommonInfectedModels.Count(); ++i )
	{
		delete[] CommonInfectedModels[i];
	}
	CommonInfectedModels.RemoveAll();

	for ( int i = 0; i < LowViolenceInfectedModels.Count(); ++i )
	{
		delete[] LowViolenceInfectedModels[i];
	}
	LowViolenceInfectedModels.RemoveAll();

	// Find infected player models
	PrecacheInfectedModels( this, &CommonInfectedModels, &LowViolenceInfectedModels );
	if ( !LowViolenceInfectedModels.Count() || !CommonInfectedModels.Count() )
	{
		// Precache something else so we don't run into problems
		const char *defaultFilename = "models/infected/common_male_tshirt_cargos.mdl";
		if ( !LowViolenceInfectedModels.Count() )
		{
			LowViolenceInfectedModels.AddToTail( CloneString( defaultFilename ) );
		}
		if ( !CommonInfectedModels.Count() )
		{
			CommonInfectedModels.AddToTail( CloneString( defaultFilename ) );
		}
		PrecacheModel( defaultFilename );
	}

	if ( TheDirector->IsBackgroundMap() || V_stristr( STRING( gpGlobals->mapname ), "background" ) != NULL )
	{
		// Precache all infected models on the background map (even when not actually running in background mode, so we build reslists properly)
		KeyValues *data = TheDirector->GetPopulationData();
		Assert( data );

		CUtlVector< const char * > filenames;	// don't precache the same model multiple times here

		KeyValues *populationKey = NULL;
		for ( populationKey = data->GetFirstTrueSubKey(); populationKey; populationKey = populationKey->GetNextTrueSubKey() )
		{
			for ( KeyValues *modelKey = populationKey->GetFirstValue(); modelKey; modelKey = modelKey->GetNextValue() )
			{
				const char *modelBaseName = modelKey->GetName();
				CFmtStr modelFilename( "models/infected/%s.mdl", modelBaseName );

				// Check for duplicates in the models precached normally
				bool duplicate = false;
				for ( int i = 0; i < CommonInfectedModels.Count(); ++i )
				{
					const char *precachedModelName = CommonInfectedModels[i];
					if ( FStrEq( precachedModelName, modelFilename.Access() ) )
					{
						duplicate = true;
						break;
					}
				}

				if ( duplicate )
					continue;

				// Check for duplicates in the models precached here
				for ( int i = 0; i < filenames.Count(); ++i )
				{
					const char *precachedModelName = filenames[i];
					if ( FStrEq( precachedModelName, modelFilename.Access() ) )
					{
						duplicate = true;
						break;
					}
				}

				if ( duplicate )
					continue;

				string_t str = AllocPooledString( modelFilename );
				const char *pooledFilename = STRING( str );
				filenames.AddToTail( pooledFilename );
				PrecacheModel( modelFilename );
			}
		}
	}

	PrecacheModel( "models/infected/gibs/gibs.mdl" );

	for ( int i = 0; i < MAX_FALLEN_ITEMS; i++ )
	{
		if ( gFallenAttachmentInfo[i].pocketName[0] != 0 )
		{
			PrecacheModel( gFallenAttachmentInfo[i].pocketName );
		}
	}

	PrecacheScriptSound( "Zombie.Sleeping" );
	PrecacheScriptSound( "Zombie.Wander" );
	PrecacheScriptSound( "Zombie.BecomeEnraged" );
	PrecacheScriptSound( "Zombie.Rage" );
	PrecacheScriptSound( "Zombie.RageAtVictim" );
	PrecacheScriptSound( "Zombie.BecomeAlert" );
	PrecacheScriptSound( "Zombie.Alert" );
	PrecacheScriptSound( "Zombie.Shoved" );
	PrecacheScriptSound( "Zombie.AttackMiss" );
	PrecacheScriptSound( "Zombie.ClawScrape" );
	PrecacheScriptSound( "Zombie.Die" );
	PrecacheScriptSound( "Zombie.IgniteScream" );
	PrecacheScriptSound( "Zombie.Shot" );
	PrecacheScriptSound( "Zombie.Punch" );
	PrecacheScriptSound( "Zombie.BulletImpact" );
	PrecacheScriptSound( "Zombie.HeadlessCough" );
	PrecacheScriptSound( "MegaMobIncoming" );
	PrecacheScriptSound( "Blood.Spurt" );
	PrecacheScriptSound( "Melee.HitHead" );
	PrecacheScriptSound( "Melee.HitBody" );
	PrecacheScriptSound( "Melee.HitLimb" );
	PrecacheScriptSound( "CEDA.suit.deflate" );

	PrecacheParticleSystem( "blood_atomized" );

	PrecacheParticleSystem("blood_spray_clown");

	PrecacheScriptSound( "Clown.Default.RunLeft" );
	PrecacheScriptSound( "Clown.Default.RunRight" );

	PrecacheModel( "error.mdl" );

	REGISTER_PRIVATE_ACTIVITY( ACT_EXP_IDLE );
	REGISTER_PRIVATE_ACTIVITY( ACT_EXP_ANGRY );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Store where we were last hit, prioritizing simultaneous hits
 */
void Infected::RememberLastHitGroup( const trace_t *trace )
{
	int hitGroup = trace->hitgroup;

	// if we're getting simultaneous bullet impacts, remember the highest priority hit
	if ( gpGlobals->framecount == m_lastHitGroupFrame )
	{
		// only remember this impact if it's more important
		switch ( GetLastHitGroup() )
		{
		case HITGROUP_HEAD:
			// headshot is most important
			return;

		case HITGROUP_LEFTARM:
		case HITGROUP_RIGHTARM:
			if ( hitGroup != HITGROUP_HEAD )
			{
				// only headshot is more important than arm shots
				return;
			}

		case HITGROUP_LEFTLEG:
		case HITGROUP_RIGHTLEG:
			if ( hitGroup != HITGROUP_HEAD &&
			        hitGroup != HITGROUP_LEFTARM &&
			        hitGroup != HITGROUP_RIGHTARM )
			{
				// headshots and arm shots are more important
				return;
			}
		}
	}

	SetLastHitGroup( hitGroup );
	m_lastHitGroupFrame = gpGlobals->framecount;
	m_nForceBone = trace->physicsbone;
}

ConVar ZombieNonHeadDamageFactorEasy( "z_non_head_damage_factor_easy", "2", FCVAR_CHEAT, "Damage to zombie from non-headshots is multiplied by this factor" );
ConVar ZombieNonHeadDamageFactorNormal( "z_non_head_damage_factor_normal", "1.0", FCVAR_CHEAT, "Damage to zombie from non-headshots is multiplied by this factor" );
ConVar ZombieNonHeadDamageFactorHard( "z_non_head_damage_factor_hard", "0.75", FCVAR_CHEAT, "Damage to zombie from non-headshots is multiplied by this factor" );
ConVar ZombieNonHeadDamageFactorExpert( "z_non_head_damage_factor_expert", "0.5", FCVAR_CHEAT, "Damage to zombie from non-headshots is multiplied by this factor" );
ConVar z_experimental_blast_damage_probability( "z_experimental_blast_damage_probability", "100", FCVAR_CHEAT, "Damage to zombie from explosion will use new cutouts - probability, %" );
ConVar z_fatal_blast_incineration_probability( "z_fatal_blast_incineration_probability", IsX360() ? "75" : "0" );
ConVar z_fatal_blast_min_ragdolls("z_fatal_blast_min_ragdolls", "2" );
ConVar z_fatal_blast_max_ragdolls("z_fatal_blast_max_ragdolls", "16" );
//ConVar z_experimental_blast_damage_fatal( "z_experimental_blast_damage_fatal" , "1", FCVAR_CHEAT, "This flag prevents blasting half-bodies after non-fatal damage");
ConVar ZombieNonHeadDamageFactorMultiplier( "z_non_head_damage_factor_multiplier", "1.0", FCVAR_NONE, "Damage to zombie from non-headshots is multiplied by this factor. Used in realism mode." );
ConVar z_head_damage_causes_wounds( "z_head_damage_causes_wounds", "0", FCVAR_NONE, "Head damage with any weapon can cause wounds. Used in realism mode." );
ConVar ZombieUseNextDifficultyDamageFactor( "z_use_next_difficulty_damage_factor", "0", FCVAR_NONE, "If set, uses the next higher difficulty mode for the purposes of damage factoring." );

//--------------------------------------------------------------------------------------------------------
// A little helper for the Riot Control uncommon. Requires a CHEST attachment!
//--------------------------------------------------------------------------------------------------------
bool WasAttackedFromFront( Infected *me, const CTakeDamageInfo &info )
{
	Vector vecDir;
	if ( info.GetDamageType() & DMG_MELEE )
	{
		// body to body check for melee damage
		vecDir = me->WorldSpaceCenter() - info.GetAttacker()->WorldSpaceCenter();
	}
	else
	{
		// Hit by a bullet or a buckshot.
		// Safe to do this because it's a bullet and the shooter couldn't have moved.
		vecDir = info.GetDamagePosition() - info.GetInflictor()->WorldSpaceCenter();
	}
	VectorNormalize( vecDir );

	Vector vecForward;
	Vector vecPosition;
	me->GetAttachment( "chest", vecPosition, &vecForward );

	float flDot = DotProduct( vecForward, vecDir );

	if( flDot < 0.0f )
	{
		// Yes, attacked from the front.
		return true;
	}

	// No.
	return false;
}

//----------------------------------------------------------------------------------------------------------
int	Infected::OnTakeDamage( const CTakeDamageInfo &info )
{
	if ( info.GetDamageType() & DMG_STUMBLE )
	{
		if ( GetClass() != ZOMBIE_WITCH )
		{
			OnShoved( info.GetInflictor() );
		}
	}

	// Potentially redundant with the wound requesting in TraceAttack, but ensures that DMG_FULLGIB causes
	// a half-body wound.  It's safe to do extra RequestWound calls.
	if ( info.GetDamageType() & DMG_FULLGIB )
	{
		if ( info.GetDamage() >= GetHealth() )
		{
			CUtlVector<int> &halfBodyWounds = GetDamageCutoutHalfBodyWounds( GetGender() );
			if ( halfBodyWounds.Count() > 0 )
			{
				int nWound = halfBodyWounds[rand() % halfBodyWounds.Count()];
				RequestWound( nWound );

				SetLimbForce( info.GetDamageForce() );
			}
		}

		//-----------------------------------------------------------------
		// Every once in a while, add some extra gore. 
		//-----------------------------------------------------------------
		if( !UTIL_IsLowViolence() )
		{
			if( RandomInt( 0, 10 ) <= 4 )
			{
				QAngle angles;
				Vector vecUp( 0, 0, -1 );
				VectorAngles( vecUp, angles );

				DispatchParticleEffect( "blood_impact_headshot_01", info.GetDamagePosition(), angles );
			}
		}
	}
	if ( HasInfectedFlags( INFECTED_FLAG_CHEST_PROTECTED ) && (info.GetDamageType() & (DMG_BULLET|DMG_BUCKSHOT|DMG_MELEE)) && !(info.GetDamageType() & DMG_BLAST) && info.GetAttacker() != NULL )
	{
		if( WasAttackedFromFront( this, info ) )
		{
			// The bullet/buckshot struck armor
			DispatchParticleEffect( "impact_armor", info.GetDamagePosition(), GetAbsAngles() );

			float flDistSqr = info.GetAttacker()->GetAbsOrigin().DistToSqr( GetAbsOrigin() );
			// Shot from the front with a sniper rifle or a shotgun from close-range. Stagger.
			if( ( (info.GetDamageType() & DMG_BUCKSHOT) && flDistSqr <= Square( 456.0f ) ) || info.GetDamage() >= 90.0f )
			{
				if( !IsStumbling() )
				{
					MyNextBotPointer()->OnShoved( info.GetAttacker() );
				}
			}

			// Do no damage
			return 0;
		}
	}

	if ( HasInfectedFlags( INFECTED_FLAG_HEADSHOT_ONLY ) )
	{
		// Bullet and melee damage should be ignored. If a melee attack already decapitated this common, let it fall through to kill the poor bastard
		if ( !m_bDecapitated && (info.GetDamageType() & (DMG_BULLET|DMG_BUCKSHOT|DMG_MELEE)) && !(info.GetDamageType() & (DMG_BLAST|DMG_HEADSHOT|DMG_FULLGIB)) && info.GetAttacker() != NULL )
		{
			if( !IsStumbling() )
			{
				MyNextBotPointer()->OnShoved( info.GetAttacker() );
			}

			// Do no damage
			return 0;
		}
	}

	return BaseClass::OnTakeDamage( info );
}


class CFatalBlastVictimCount
{
public:
	CFatalBlastVictimCount()
	{
		m_nLastFrame = 0;
		m_nVictims = 0;
	}

	void Refresh()	
	{
		if( m_nLastFrame != gpGlobals->framecount )
		{
			m_nLastFrame = gpGlobals->framecount;
			m_nVictims = 0;		
		}
	}
	
	int NumVictims()
	{
		return m_nVictims;
	}
	
	void AddVictim()
	{
		m_nVictims++;
	}
	
protected:
	int m_nLastFrame;
	int m_nVictims;
};

static CFatalBlastVictimCount s_fatalBlastVictimCount;


//----------------------------------------------------------------------------------------------------------
void Infected::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	RememberLastHitGroup( ptr );

	CTakeDamageInfo adjustedInfo = info;

	if ( ( info.GetDamageType() & DMG_BURN ) && ( info.GetDamageType() & ( DMG_BULLET | DMG_BUCKSHOT ) ) )
	{
		// Burn damage combined with bullet or buckshot - hit by incendiary ammo!
		Ignite( 30.0f, info.GetAttacker() );
	}

	// Like Player's GetAdjustedDamage step, modify the damage now.
	if ( ( info.GetDamageType() & DMG_BUCKSHOT ) && info.GetAttacker() )
	{
		
		bool scaleDamage = true;
		
		if ( GetClass() == ZOMBIE_WITCH )	// in realism modes, don't allow 1 shot kills for the witch! 
		{
			extern ConVar mp_gamemode;
			const char *pszGameMode = mp_gamemode.GetString();
			const bool realismVS = pszGameMode && FStrEq( "mutation12", pszGameMode );
			const bool ironMan = pszGameMode && FStrEq( "mutation8", pszGameMode );
			if ( realismVS || ironMan || CTerrorGameRules::IsRealismMode() )
			{
				scaleDamage = false;
			}
		}

		//DevMsg( "Infected::TraceAttack %s -> %s : scale damage? %s\n",
		//	info.GetAttacker() ? info.GetAttacker()->GetDebugName() : "UNKNOWN", GetDebugName(), scaleDamage ? "YES" : "NO" );

		if ( scaleDamage )
		{
			const float damageDistance = GetRangeTo( info.GetAttacker() );

			if ( damageDistance <= ZombieShotgunBonusDamageRange.GetFloat() )
			{
				// shotgun hits are extra damaging if close - quadratically ramp up to max at point blank range
				float factor = 1.0f - ( damageDistance / ZombieShotgunBonusDamageRange.GetFloat() );
				factor *= factor;

				adjustedInfo.SetDamage( adjustedInfo.GetDamage() + factor * ( adjustedInfo.GetDamage() * ( ZombieShotgunBonusDamageMultiplier.GetFloat() - 1.0f ) ) );
			}
		}
	}

	if ( ptr->hitgroup == HITGROUP_HEAD )
	{
		// The damage info needs to be told it is a headshot, just like in CSPlayer's TraceAttack
		adjustedInfo.AddDamageType( DMG_HEADSHOT );
	}
	else if ( !( adjustedInfo.GetDamageType() & DMG_MELEE ) )
	{
		// Non-headshot damage is halved on harder difficulty levels (except for the hunting rifle)
		int iDifficulty = GetDifficulty();
		if ( ZombieUseNextDifficultyDamageFactor.GetBool() )
		{
			iDifficulty = clamp( iDifficulty+1, DIFFICULTY_EASY, DIFFICULTY_IMPOSSIBLE );
		}

		switch ( iDifficulty )
		{
		case DIFFICULTY_EASY:
			adjustedInfo.ScaleDamage( ZombieNonHeadDamageFactorEasy.GetFloat() );
			break;
		case DIFFICULTY_NORMAL:
			adjustedInfo.ScaleDamage( ZombieNonHeadDamageFactorNormal.GetFloat() );
			break;
		case DIFFICULTY_HARD:
			adjustedInfo.ScaleDamage( ZombieNonHeadDamageFactorHard.GetFloat() );
			break;
		case DIFFICULTY_IMPOSSIBLE:
			adjustedInfo.ScaleDamage( ZombieNonHeadDamageFactorExpert.GetFloat() );
			break;
		}

		adjustedInfo.ScaleDamage( ZombieNonHeadDamageFactorMultiplier.GetFloat() );

		CAmmoDef* pAmmoDef = GetAmmoDef();
		int nAmmoFlags = pAmmoDef->Flags( adjustedInfo.GetAmmoType() );

		if ( IsA( ZOMBIE_NORMAL ) &&
		 	( ( nAmmoFlags & AMMO_ONE_SHOT_COMMON_ALWAYS ) || ( !CTerrorGameRules::IsRealismMode() && ( nAmmoFlags & AMMO_ONE_SHOT_COMMON_EXCEPT_REALISM ) ) ) )
		{
			if ( GetGender() == GENDER_FALLEN )
			{
				// 2 shots max from weapons that normally one-shot
				adjustedInfo.SetDamage( GetMaxHealth() >> 1 );
			}
			else
			{
				// We must do at least a common's health worth of damage
				if ( adjustedInfo.GetDamage() < GetMaxHealth() )
					adjustedInfo.SetDamage( GetMaxHealth() );
			}
		}
	}

	// Ensure that they're going to die if it's fatal blast or fullgib
	if ( info.IsFatalBlastDamage() || ( info.GetDamageType() & ( DMG_FULLGIB | DMG_CHAINSAW ) ) )
	{
		if ( !IsA( ZOMBIE_WITCH ) )
		{
			adjustedInfo.SetDamage( GetHealth() );
		}
	}

	// Since this code only runs on the server, make sure it shows the tempents it creates.
	CDisablePredictionFiltering disabler;

	DoBloodEffect( adjustedInfo.GetDamage(), adjustedInfo, vecDir, ptr );

	AddMultiDamage( adjustedInfo, this );

	// in case of an explosion, experimental feature: some number of cutouts will be from the end of the damage array (for testing of half-body wounds)
	CUtlVector<int> &halfBodyWounds = GetDamageCutoutHalfBodyWounds( GetGender() );
	int numBlastCutouts = halfBodyWounds.Count();

	// Melee weapons can cause special-case decapitations
	CTerrorWeapon *pTerrorWeapon = adjustedInfo.GetWeapon() ? ToTerrorWeapon( adjustedInfo.GetWeapon() ) : NULL;
	if ( pTerrorWeapon && pTerrorWeapon->GetWeaponID() == WEAPON_MELEE )
	{
		CTerrorMeleeWeapon *pMeleeWeapon = dynamic_cast<CTerrorMeleeWeapon *>( adjustedInfo.GetWeapon() );
		if ( pMeleeWeapon->GetMeleeWeaponInfo()->m_bDecapitates )
		{
			if ( CheckForCustomWoundEffect( WOUND_DECAPITATE, ptr->hitbox ) )
			{
				if ( adjustedInfo.GetDamageType() & DMG_SLASH )
				{
					// pop mostly straight up
					SetLimbForce( ( adjustedInfo.GetDamageForce() * 0.05f ) + Vector( 0.0f, 0.0f, RandomFloat( 400.0f, 500.0f ) ) );
				}
				else if ( adjustedInfo.GetDamageType() & DMG_CLUB )
				{
					SetLimbForce( adjustedInfo.GetDamageForce() * z_gib_force_factor.GetFloat() + Vector( 0.0f, 0.0f, 300.0f ) );
				}
				else
				{
					SetLimbForce( adjustedInfo.GetDamageForce() * z_gib_force_factor.GetFloat() );
				}

				if ( info.GetAttacker() && ! m_bDecapitated )
				{
					CTerrorPlayer *pAttacker = ToTerrorPlayer( info.GetAttacker() );
					if ( pAttacker )
					{
						IGameEvent *event = gameeventmanager->CreateEvent( "infected_decapitated" );
						if( event )
						{
							event->SetInt("userid", pAttacker->GetUserID() );
							event->SetString( "weapon", pMeleeWeapon->GetResponseRulesWeaponName() );
							gameeventmanager->FireEvent( event );
						}
					}
				}
				m_bDecapitated = true; // To prevent the event from firing more than once on dying zombies.

				return;
			}
		}
	}

	// If the damage is blast damage, do half-body wounds
	if ( info.IsFatalBlastDamage() && ( numBlastCutouts > 0 ) )
	{
		SetLimbForce( adjustedInfo.GetDamageForce() * z_gib_explosion_force_factor.GetFloat() );

		s_fatalBlastVictimCount.Refresh();
		int nVictims = s_fatalBlastVictimCount.NumVictims();

		// Check for atomization 
		if ( nVictims > z_fatal_blast_max_ragdolls.GetInt() // there are 16+ victims?! Incinerate !
		|| ( nVictims >= z_fatal_blast_min_ragdolls.GetInt() && RandomInt(0, 100) < z_fatal_blast_incineration_probability.GetInt() ) 
		|| UTIL_IsLowViolence() // LV always atomizes everyone
		)
		{
			// Also need to spawn mist
			UTIL_Remove( this );
		}
		else
		{
			s_fatalBlastVictimCount.AddVictim(); // we're adding the victim

			// Pick a half-body wound
			int nWound = halfBodyWounds[rand() % numBlastCutouts];
			if( nWound >= 0 && nWound < GetDamageCutoutInfoArray( GetGender() ).Count() )
			{
				RequestWound( nWound );
			}
		}
	}
	else // handle all the other wound types
	{
		SetLimbForce( adjustedInfo.GetDamageForce() * z_gib_force_factor.GetFloat() );

		// Check for fullgib
		if ( ( info.GetDamageType() & DMG_FULLGIB ) && ( numBlastCutouts > 0 ))
		{
			// Pick a half-body wound
			int nWound = halfBodyWounds[rand() % numBlastCutouts];
			if( nWound >= 0 && nWound < GetDamageCutoutInfoArray( GetGender() ).Count() )
			{
				RequestWound( nWound );
			}
		}

		// Check chainsaw
		else if ( adjustedInfo.GetDamageType() & DMG_CHAINSAW )
		{
			SetLimbForce( adjustedInfo.GetDamageForce() + Vector( 0.0f, 0.0f, RandomFloat( 700.0f, 1000.0f ) ) );
			CheckForCustomWoundEffect( WOUND_CHAINSAW );
		}

		// Melee next
		else if ( adjustedInfo.GetDamageType() & DMG_MELEE )
		{
			CTerrorMeleeWeapon *pMeleeWeapon = ToTerrorMeleeWeapon( (CBaseCombatWeapon *)info.GetWeapon() );
			if ( pMeleeWeapon )
			{
				CBaseEntity *pAttacker = info.GetAttacker();
				if ( pAttacker )
				{
					float angleDelta = AngleNormalize( pAttacker->GetAbsAngles()[YAW] - GetAbsAngles()[YAW] );
					bool bBackAttack = ( angleDelta > -90.0f ) && ( angleDelta < 90.0f );

					CheckForMeleeWoundEffect( ptr->hitbox, ptr->hitgroup, adjustedInfo.GetDamageType(), bBackAttack, pMeleeWeapon->GetMeleeAnimInfo()->m_startDir, pMeleeWeapon->GetMeleeAnimInfo()->m_endDir );
				}
			}

			// We get a lot of low damage trackattacks from melee, but only the first one need play a sound
			if ( adjustedInfo.GetDamage() > 10 )
			{
				// Play some impact sounds 
				switch( ptr->hitgroup )
				{
					case HITGROUP_HEAD:
						EmitSound( "Melee.HitHead" );
						break;

					case HITGROUP_CHEST:
					case HITGROUP_STOMACH:
						EmitSound( "Melee.HitBody" );
						break;

					case HITGROUP_LEFTARM:	
					case HITGROUP_RIGHTARM:
					case HITGROUP_LEFTLEG:			
					case HITGROUP_RIGHTLEG:
						EmitSound( "Melee.HitLimb" );
						break;

					default:
						break;
				}
			}
		}

		// DMG_DISMEMBER indicates that it's bullet damage that can cause a wound or remove a limb
		else if ( ( adjustedInfo.GetDamageType() & DMG_DISMEMBER ) || 
			( ptr->hitgroup == HITGROUP_HEAD && (HasInfectedFlags( INFECTED_FLAG_HEADSHOT_ONLY ) || z_head_damage_causes_wounds.GetBool()) ) ) // head shots can always show hit effects in realism mode.
		{
			// HACK: Hunting/sniper rifles always cause full decaps by hitting hitbox 14
			if ( ( adjustedInfo.GetAmmoType() == GetAmmoDef()->Index( AMMO_TYPE_HUNTINGRIFLE ) ) ||
				( adjustedInfo.GetAmmoType() == GetAmmoDef()->Index( AMMO_TYPE_SNIPERRIFLE ) ) )
			{
				if ( ( ptr->hitbox == 15 ) || ( ptr->hitbox == 16 ) )
				{
					ptr->hitbox = 14;
				}
			}

			bool bFatal = ( adjustedInfo.GetDamage() >= GetHealth() ) || ( adjustedInfo.GetDamageType() & DMG_HEADSHOT );
			if ( HasInfectedFlags( INFECTED_FLAG_FALLEN ) && ptr->hitgroup == HITGROUP_HEAD )
			{
				// For the fallen survivor, headshots are fatal only if you catch him in an idle state
				bFatal = IsNeutral();
			}
			CheckForBulletWoundEffect( ptr->hitbox, ptr->hitgroup, bFatal );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void Infected::DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	if( HasInfectedFlags( INFECTED_FLAG_CHEST_PROTECTED ) && (info.GetDamageType() & (DMG_BULLET|DMG_BUCKSHOT|DMG_MELEE)) && info.GetAttacker() != NULL )
	{
		if( WasAttackedFromFront( this, info ) )
		{
			// The bullet/buckshot struck armor - no blood.
			return;
		}
	}

	// Zero-damage attacks cause no blood effects
	if ( flDamage == 0.0f )
	{	
		return;
	}

	// This does smaller splotches on us and splats blood on the world.
	TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );

	if ( ptr->hitgroup != HITGROUP_HEAD ||
		 ( info.GetDamageType() != DMG_DISMEMBER && z_head_damage_causes_wounds.GetBool() == false ) )
	{
		// Now we bleed in a way specific to who we are.
		// But not from a head shot, which will do a different effect.
		Vector bloodNormal = vecDir * -1;
		QAngle bloodAngles;
		VectorAngles( bloodNormal, bloodAngles );
		Vector vecVelocity = this->GetAbsVelocity();

		if ( info.GetDamageType() & DMG_BUCKSHOT )
		{
			DispatchParticleEffect( "blood_impact_infected_01_shotgun", ptr->endpos, vecVelocity, bloodAngles );
		}
		else
		{
			DispatchParticleEffect( "blood_impact_infected_01", ptr->endpos, vecVelocity, bloodAngles );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool Infected::IsNeutral( void ) const
{
	bool bIsNeutral = false;

	// For the fallen survivor, headshots only kill if you catch him in an idle state
	const ZombieBotBody *pBody = GetBodyInterface();
	if ( pBody )
	{
		const Activity bodyActivity = pBody->GetActivity();
		switch( bodyActivity )
		{
		case ACT_TERROR_IDLE_NEUTRAL:
		case ACT_TERROR_IDLE_ALERT_AHEAD:
		case ACT_TERROR_CROUCH_IDLE_NEUTRAL:
		case ACT_TERROR_SIT_IDLE:
		case ACT_TERROR_WALK_NEUTRAL:
			bIsNeutral = true;
			break;
		}
	}
	return bIsNeutral;
}

//--------------------------------------------------------------------------------------------------------
bool Infected::IsValidHitgroupForWound( int hitgroup )
{
	if ( HasInfectedFlags( INFECTED_FLAG_HEADSHOT_ONLY ) )
	{
		// Infected only get two wounds, so reserve one for the head shot.
		if ( hitgroup != HITGROUP_HEAD && ( m_iRequestedWound1 != -1 || m_iRequestedWound2 != -1 ) )
			return false;

		switch ( hitgroup )
		{
		// Don't remove legs so the commons can keep attacking
		case HITGROUP_LEFTLEG:
		case HITGROUP_RIGHTLEG:
			return false;

		default:
			return true;
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
void Infected::CheckForMeleeWoundEffect( int hitbox, int hitgroup, int iDamageType, bool bBackAttack, MeleeSwingDirection start, MeleeSwingDirection end )
{
	if ( ( m_iRequestedWound1 != -1 ) && ( m_iRequestedWound2 != -1 ) )
		return;

	if ( !IsValidHitgroupForWound( hitgroup ) )
			return;

	int PotentialWoundArray[8];
	int nPotentialWounds = 0;

	CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( GetGender() );

	for ( int iWound = 0; iWound < damageInfo.Count(); iWound++ )
	{
		// If it's slash damage, only consider wounds that are slash or dismembers
		if ( ( iDamageType & DMG_SLASH ) && ( ( damageInfo[iWound].m_Type & ( WOUND_SLASH | WOUND_DISMEMBER ) ) == 0 ) )
			continue;

		// If it's club damage, only consider wounds that are blunt
		if ( ( iDamageType & DMG_CLUB ) && ( ( damageInfo[iWound].m_Type & WOUND_BLUNT ) == 0 ) )
			continue;

		// If we're considering a slash wound, check that swing starts and ends match
		if ( damageInfo[iWound].m_Type & WOUND_SLASH )
		{
			if ( ( damageInfo[iWound].m_SwingStart != start ) || ( damageInfo[iWound].m_SwingEnd != end ) )
				continue;
		}

		// If we're considering a slash wound, check back/front
		if ( ( damageInfo[iWound].m_Type & WOUND_SLASH ) && ( damageInfo[iWound].m_bBackWound != bBackAttack ) )
			continue;

		// If we're considering a slash wound, check that we don't already have one active
		if ( ( damageInfo[iWound].m_Type & WOUND_SLASH ) && ( m_iRequestedWound1 != -1 ) && ( ( damageInfo[m_iRequestedWound1].m_Type & WOUND_SLASH ) != 0 ) )
			continue;

		for ( int iHitBox = 0; iHitBox < damageInfo[iWound].m_nHitBoxes; iHitBox++ )
		{
			if ( ( damageInfo[iWound].m_HitBoxArray[iHitBox] >= 0 ) &&
				( damageInfo[iWound].m_HitBoxArray[iHitBox] == hitbox ) )
			{
				if ( nPotentialWounds < 8 )
					PotentialWoundArray[nPotentialWounds++] = iWound;
			}
		}
	}

	if ( nPotentialWounds > 0 )
	{
		int iSelectedWound = PotentialWoundArray[ RandomInt( 0, nPotentialWounds - 1 ) ];
		RequestWound( iSelectedWound );
	}
}

//--------------------------------------------------------------------------------------------------------
void Infected::CheckForBulletWoundEffect( int hitbox, int hitgroup, bool bFatal )
{
	if ( ( m_iRequestedWound1 != -1 ) && ( m_iRequestedWound2 != -1 ) )
		return;

	if ( !IsValidHitgroupForWound( hitgroup ) )
		return;

	int PotentialWoundArray[8];
	int nPotentialWounds = 0;

	CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( GetGender() );

	for ( int iWound = 0; iWound < damageInfo.Count(); iWound++ )
	{
		// Ignore fatal-only wounds if we're not fatally wounded
		if ( damageInfo[iWound].m_bFatal && !bFatal )
			continue;

		// Ignore non-gunshot wounds
		if ( ( damageInfo[iWound].m_Type & WOUND_GUNSHOT ) == 0 )
			continue;

		for ( int iHitBox = 0; iHitBox < damageInfo[iWound].m_nHitBoxes; iHitBox++ )
		{
			if ( ( damageInfo[iWound].m_HitBoxArray[iHitBox] >= 0 ) &&
				 ( damageInfo[iWound].m_HitBoxArray[iHitBox] == hitbox ) )
			{
				if ( nPotentialWounds < 8 )
					PotentialWoundArray[nPotentialWounds++] = iWound;
			}
		}
	}

	if ( nPotentialWounds > 0 )
	{
		RequestWound( PotentialWoundArray[RandomInt( 0, nPotentialWounds - 1 )] );
	}
}

//--------------------------------------------------------------------------------------------------------
bool Infected::CheckForCustomWoundEffect( int iWoundType, int hitbox )
{
	if ( ( m_iRequestedWound1 != -1 ) && ( m_iRequestedWound2 != -1 ) )
		return false;

	int PotentialWoundArray[8];
	int nPotentialWounds = 0;

	CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( GetGender() );

	for ( int iWound = 0; iWound < damageInfo.Count(); iWound++ )
	{
		// Ignore non-chainsaw wounds
		if ( ( damageInfo[iWound].m_Type & iWoundType ) == 0 )
			continue;

		if ( hitbox != -1 )
		{
			for ( int iHitBox = 0; iHitBox < damageInfo[iWound].m_nHitBoxes; iHitBox++ )
			{
				if ( ( damageInfo[iWound].m_HitBoxArray[iHitBox] >= 0 ) &&
					( damageInfo[iWound].m_HitBoxArray[iHitBox] == hitbox ) )
				{
					PotentialWoundArray[nPotentialWounds++] = iWound;
				}
			}
		}
		else
		{
			PotentialWoundArray[nPotentialWounds++] = iWound;
		}
	}

	if ( nPotentialWounds > 0 )
	{
		RequestWound( PotentialWoundArray[RandomInt( 0, nPotentialWounds - 1 )] );
		return true;
	}

	return false;
}

int Infected::GetRequestedWound( int iSlot ) const
{
	if ( iSlot < 0 || iSlot >= 2 )
		return -1;

	return iSlot == 0 ? m_iRequestedWound1.Get() : m_iRequestedWound2.Get();
}

bool Infected::RequestWound( int iWound )
{
	if ( UTIL_IsLowViolence() || ( z_skip_wounds.GetInt() == 1 ) )
		return false;

	// A request of wound -1 clears all wounds
	if ( iWound == -1 )
	{
		m_iRequestedWound1 = -1;
		m_iRequestedWound2 = -1;
		return true;
	}

	// Don't duplicate wounds
	if ( ( m_iRequestedWound1 == iWound ) || ( m_iRequestedWound2 == iWound ) )
	{
		return false;
	}

	// Never allow more than 2 wounds
	if ( m_iRequestedWound2 != -1 )
	{
		return false;
	}

	CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( GetGender() );

	// Don't overrun our array
	if ( iWound >= damageInfo.Count() )
	{
		return false;
	}

	if ( damageInfo[iWound].m_nHitBoxes == 0 )
	{
		//Msg( "[%d] Setting half-body wound to %d\n", entindex(), iWound );
		m_iRequestedWound1 = iWound;
		m_iRequestedWound2 = -1;
		return true;
	}

	// If we don't have a first wound yet, we're good to go
	if ( m_iRequestedWound1 == -1)
	{
		//Msg( "[%d]Setting initial wound to %d\n", entindex(), iWound );
		m_iRequestedWound1 = iWound;
		return true;
	}

	// Otherwise check if the new wound is compatible with the existing one
	if ( ( damageInfo[m_iRequestedWound1].m_nCutouts < 2 ) && ( damageInfo[iWound].m_nCutouts < 2 ) )
	{
		bool bValidWound = true;
		for ( int iExclusion = 0; iExclusion < damageInfo[m_iRequestedWound1].m_nExclusions; iExclusion++ )
		{
			if ( damageInfo[m_iRequestedWound1].m_ExclusionList[iExclusion] == iWound )
			{
				bValidWound = false;
				break;
			}
		}

		if ( bValidWound )
		{
			//Msg( "[%d]Wound %d compatible with %d, activating\n", entindex(), m_iRequestedWound1.Get(), iWound );
			m_iRequestedWound2 = iWound;
			return true;
		}
		else
		{
			//Msg( "[%d]Wound %d not compatible with %d, disregarding\n", entindex(), m_iRequestedWound1.Get(), iWound );
		}
	}

	return false;
}

//----------------------------------------------------------------------------------------------------------
/**
 * Find an idle version of the current part for the given bodygroup
 */
bool Infected::SetIdleBodyGroupVariant( const char *group, const char *part )
{
	if ( ZombieExpressions.GetBool() )
	{
		int layerIndex = FindGestureLayer( ACT_EXP_IDLE );
		if ( IsValidLayer( layerIndex ) )
		{
			return true; // already idle
		}

		layerIndex = FindGestureLayer( ACT_EXP_ANGRY );
		if ( IsValidLayer( layerIndex ) )
		{
			// remove angry
			RemoveLayer( layerIndex );
		}

		// Add idle
		layerIndex = AddGesture( ACT_EXP_IDLE, false );
		if ( IsValidLayer( layerIndex ) )
		{
			SetLayerLooping( layerIndex, true );
		}
		return true;
	}

	Assert( GetModelPtr() );

	int bodyGroup = FindBodygroupByName( group );
	if ( bodyGroup < 0 || bodyGroup >= GetNumBodyGroups() )
		return false;

	int current = GetBodygroup( bodyGroup );
	const char *currentName = GetBodygroupPartName( bodyGroup, current );

	if ( *currentName == 'D' )
	{
		// Once we go to Damaged, there's no going back.
		return false;
	}

	if ( *currentName == 'E' )
	{
		currentName += 3;
	}
	else
	{
		// Alert->idle is the only transition we support for now.
		return false;
	}

	int count = GetBodygroupCount( bodyGroup );
	for ( int j = 0; j < count; ++j )
	{
		const char *partName = GetBodygroupPartName( bodyGroup, j );
		if ( FStrEq( currentName, partName ) )
		{
			SetBodygroup( bodyGroup, j );
			return true;
		}
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------
/**
 * Find an alert version of the current part for the given bodygroup
 */
bool Infected::SetAlertBodyGroupVariant( const char *group, const char *part )
{
	if ( ZombieExpressions.GetBool() )
	{
		int layerIndex = FindGestureLayer( ACT_EXP_ANGRY );
		if ( IsValidLayer( layerIndex ) )
		{
			return true; // already angry
		}

		layerIndex = FindGestureLayer( ACT_EXP_IDLE );
		if ( IsValidLayer( layerIndex ) )
		{
			// remove idle
			RemoveLayer( layerIndex );
		}

		// Add angry
		layerIndex = AddGesture( ACT_EXP_ANGRY, false );
		if ( IsValidLayer( layerIndex ) )
		{
			SetLayerLooping( layerIndex, true );
		}
		return true;
	}

	Assert( GetModelPtr() );

	int bodyGroup = FindBodygroupByName( group );
	if ( bodyGroup < 0 || bodyGroup >= GetNumBodyGroups() )
		return false;

	int current = GetBodygroup( bodyGroup );
	const char *currentName = GetBodygroupPartName( bodyGroup, current );

	if ( *currentName == 'D' )
	{
		// Once we go to Damaged, there's no going back.
		return false;
	}

	if ( *currentName == 'E' )
	{
		// Alert->Alert isn't supported.
		return false;
	}

	char c = 'X';
	int target = -1;	// original variant we need to match
	int found = sscanf( currentName, "%c%d", &c, &target );
	if ( found != 2 )
	{
		return false;
	}

	int len = strlen( part );

	CUtlVector< int > alert;
	int count = GetBodygroupCount( bodyGroup );
	for ( int j = 0; j < count; ++j )
	{
		const char *partName = GetBodygroupPartName( bodyGroup, j );
		int d1 = -1;
		int match = -1;
		char *s = ( char * )stackalloc( strlen( partName ) + 1 );
		int found = sscanf( partName, "E%d_%c%d_%s", &d1, &c, &match, s );
		if ( found != 4 )
		{
			continue;
		}

		if ( *partName == 'E' && target == match && Q_strnicmp( s, part, len ) == 0 )
		{
			alert.AddToTail( j );
		}
	}

	if ( !alert.Count() )
	{
		return false;
	}

	int variant = alert[ RandomInt( 0, alert.Count()-1 ) ];
	SetBodygroup( bodyGroup, variant );
	return true;
}



//----------------------------------------------------------------------------------------------------------
/**
 * Find a damaged version of the current part for the given bodygroup
 */
bool Infected::SetDamagedBodyGroupVariant( const char *group, const char *part )
{
	Assert( GetModelPtr() );

	int bodyGroup = FindBodygroupByName( group );
	if ( bodyGroup < 0 || bodyGroup >= GetNumBodyGroups() )
		return false;

	int current = GetBodygroup( bodyGroup );
	const char *currentName = GetBodygroupPartName( bodyGroup, current );

	if ( *currentName == 'D' )
	{
		// Once we go to Damaged, there's no going back.
		return false;
	}

	if ( *currentName == 'E' )
	{
		currentName += 3;
	}

	char c = 'X';
	int target = -1;	// original variant we need to match
	int found = sscanf( currentName, "%c%d", &c, &target );
	if ( found != 2 )
	{
		return false;
	}

	int len = strlen( part );

	CUtlVector< int > damaged;
	int count = GetBodygroupCount( bodyGroup );
	for ( int j = 0; j < count; ++j )
	{
		const char *partName = GetBodygroupPartName( bodyGroup, j );
		int d1 = -1;
		int match = -1;
		char *s = ( char * ) stackalloc( strlen( partName ) + 1 );
		int found = sscanf( partName, "D%d_%c%d_%s", &d1, &c, &match, s );
		if ( found != 4 )
		{
			continue;
		}

		if ( *partName == 'D' && target == match && Q_strnicmp( s, part, len ) == 0 )
		{
			damaged.AddToTail( j );
		}
	}

	if ( !damaged.Count() )
	{
		return false;
	}

	int variant = damaged[ RandomInt( 0, damaged.Count()-1 ) ];
	SetBodygroup( bodyGroup, variant );
	return true;
}


//--------------------------------------------------------------------------------------------------------
int Infected::DrawDebugTextOverlays( void )
{
	int text_offset = BaseClass::DrawDebugTextOverlays();

	char tempstr[1024];
	Q_snprintf( tempstr, sizeof( tempstr ), "move_x: %3.2f   move_y: %3.2f",
	            GetPoseParameter( "move_x" ), GetPoseParameter( "move_y" ) );
	EntityText( text_offset, tempstr, 0 );
	text_offset++;

	Q_snprintf( tempstr, sizeof( tempstr ), "color: %d %d %d %d", ( int )m_clrRender.GetR(), ( int )m_clrRender.GetG(), ( int )m_clrRender.GetB(), ( int )m_clrRender.GetA() );
	EntityText( text_offset, tempstr, 0 );
	text_offset++;

	if ( m_debugOverlays & OVERLAY_TEXT_BIT )
	{
		for ( int i = 0; i < GetNumAnimOverlays(); ++i )
		{
			CAnimationLayer *layer = GetAnimOverlay( i );
			if ( layer->m_flWeight > 0.0f )
			{
				char tempstr[1024];
				Q_snprintf( tempstr, sizeof( tempstr ), "Layer %d (%s): order %d weight %f cycle %f",
				            i, GetSequenceActivityName( layer->m_nSequence ),
				            layer->m_nOrder.Get(), layer->m_flWeight.Get(), layer->m_flCycle.Get() );
				EntityText( text_offset, tempstr, 0 );
				text_offset++;
			}
		}

		if ( m_iRequestedWound1 != -1 )
		{
			Q_snprintf( tempstr, sizeof( tempstr ), "Wound 1: %d (%s)", m_iRequestedWound1.Get(), GetDamageCutoutInfoArray( GetGender() )[m_iRequestedWound1].m_pszModelname );
			EntityText( text_offset, tempstr, 0 );
			text_offset++;
		}
		if ( m_iRequestedWound2 != -1 )
		{
			Q_snprintf( tempstr, sizeof( tempstr ), "Wound 2: %d (%s)", m_iRequestedWound2.Get(), GetDamageCutoutInfoArray( GetGender() )[m_iRequestedWound1].m_pszModelname );
			EntityText( text_offset, tempstr, 0 );
			text_offset++;
		}
	}

	Q_snprintf( tempstr, sizeof( tempstr ), "health: %d / %d", GetHealth(), GetMaxHealth() );
	EntityText( text_offset, tempstr, 0 );
	text_offset++;

	return text_offset;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return our current 'flow' distance from last spawn
 */
float Infected::GetFlowDistance( void ) const
{
	TerrorNavArea *area = ( TerrorNavArea * )GetLastKnownArea();
	if ( area )
	{
		return area->GetFlowDistance();
	}

	return -1.0f;
}


//--------------------------------------------------------------------------------------------------------
bool Infected::IsMobRush( void ) const
{
	return m_mobRush;
}

bool Infected::IsAmbientMob( void ) const
{
	return m_ambientMob;
}

//----------------------------------------------------------------------------------------------------------
/**
 * Pick a survivor and rush them
 */
void Infected::AttackSurvivorTeam( void )
{
	m_mobRush = true;
}


void Infected::RunAmbientMob( void )
{
	m_ambientMob = true;
}

//----------------------------------------------------------------------------------------------------------
/**
 * Return true if this Infected can be removed to make way given type
 */
bool Infected::IsSacrificeFor( ZombieClassType replacementType ) const
{
	// common infected sacrifice for everything
	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we removed ourself
 */
bool Infected::TryToCull( void )
{
	if ( ZombieNoCull.GetBool() )
	{
		return false;
	}

	if ( IsMarkedForDeletion() )
	{
		return false;
	}

	TerrorNavArea *area = ( TerrorNavArea * )GetLastKnownArea();
	if ( area == NULL )
	{
		return false;
	}

	if ( TheDirector->IsBackgroundMap() )
	{
		return false;
	}

	if( HasInfectedFlags( INFECTED_FLAG_AMBIENT_MOB ) )
	{
		return false;
	}

	if ( GetBodyInterface()->IsArousal( IBody::INTENSE ) )
	{
		// mob rushers - give them a bit more time to attack before possibly culling
		const float minAliveTime = 30.0f;
		if ( GetAliveDuration() < minAliveTime )
		{
			return false;
		}
	}
	else
	{
		// wanderer
		if ( HasInfectedFlags( INFECTED_FLAG_RESERVED_WANDERER ) )
		{
			return false;
		}

		if ( !TheDirector->AreWanderersAllowed() && !TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR ) )
		{
			// wanderers are not currently allowed - remove me
			UTIL_Remove( this );
			return true;
		}

		const float minAliveTime = 2.0f;
		if ( GetAliveDuration() < minAliveTime )
		{
			return false;
		}
	}


	// if potentially visible to the Survivors, don't cull
	if ( area->IsPotentiallyVisibleToSurvivorTeam() )
	{
		return false;
	}

	// find the survivor closest to this infected
	ClosestPlayerScan closestSurvivor( GetAbsOrigin(), TEAM_SURVIVOR );
	ForEachPlayer( closestSurvivor );

	if ( closestSurvivor.m_close == NULL )
	{
		// no survivors yet
		return false;
	}

	// we use straight up distance instead of flow distance
	// since there may be one-way paths between us
	if ( closestSurvivor.IsCloserThan( TheDirector->GetZombieDiscardRange() ) )
	{
		const float hiddenTime = 3.0f;			// time to cull an out-of-sight enemy who is off the AAS
		if ( GetTimeSinceVisibleToSurvivor() < hiddenTime )
		{
			// recently seen - don't cull
			return false;
		}

		const float maxOutsideTime = 1.0f;		// time out of the active area set before cull
		if ( GetTimeOutsideOfActiveSet() < maxOutsideTime )
		{
			// in active area set - don't cull
			return false;
		}
	}

	// we are beyond the discard range, or have not been seen and are out of the active set
	// do a final real visibility check before we cull
	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR, 0, 0.0f, GetLastKnownArea() ) )
	{
		// melt back into the nav area for future respawning
		area->AddSpawnCount( 1 );

		UTIL_Remove( this );

		return true;
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Keep track of the last time a survivor could potentially have seen us
 */
void Infected::CheckSurvivorVisibility( void )
{
	TerrorNavArea *myArea = ( TerrorNavArea * )GetLastKnownArea();

	if ( myArea && myArea->IsPotentiallyVisibleToSurvivorTeam() )
	{
		m_visibleToSurvivorTimer.Start();
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Keep track of the last time we were in the Active Set
 */
void Infected::CheckActiveSet( void )
{
	m_isInActiveSet = false;

	TerrorNavArea *myArea = ( TerrorNavArea * )GetLastKnownArea();

	if ( myArea && myArea->IsInActiveSet() )
	{
		// still in active set - re-start timer
		m_outsideActiveSetTimer.Start();
		m_isInActiveSet = true;
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Draw debug info
 */
void Infected::DrawInfectedDebug()
{
	if ( !IsAlive() )
	{
		return;
	}

	int r, g, b;

	IBody *body = GetBodyInterface();
	if ( body == NULL )
	{
		return;
	}

	if ( body->IsArousal( IBody::NEUTRAL ) )
	{
		if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR ) )
		{
			r = 0;
			g = 150;
			b = 0;
		}
		else
		{
			if ( HasBeenSeenBySurvivors() )
			{
				r = 255;
				g = 255;
				b = 0;
			}
			else
			{
				r = 100;
				g = 100;
				b = 0;
			}
		}
	}
	else if ( body->IsArousal( IBody::ALERT ) )
	{
		r = 255;
		g = 150;
		b = 255;
	}
	else
	{
		r = 255;
		g = 0;
		b = 255;
	}


	NDebugOverlay::Circle( GetAbsOrigin(), Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 20.0f, r, g, b, 255, true, 0.1f );

	/*
	char str[512];

	TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
	if (area)
	{
		Q_snprintf( str, sizeof(str), "Flow: %3.2f", area->GetFlowDistance() );
	}
	else
	{
		Q_snprintf( str, sizeof(str), "Flow: NULL" );
	}

	NDebugOverlay::EntityText( entindex(), 1, str, 0.1f );
	*/

	if ( ZombieDebugInfectedServerAnim.GetBool() )
	{
		MDLCACHE_CRITICAL_SECTION();
		int line = 10;
		CStudioHdr *hdr = GetModelPtr();
		if ( hdr && ZombieDebugInfectedServerAnim.GetInt() == entindex() )
		{
			// pose params
			for ( int i = 0; i < hdr->GetNumPoseParameters(); ++i )
			{
				const mstudioposeparamdesc_t &pose = hdr->pPoseParameter( i );
				const char *poseName = pose.pszName();
				float currentValue = GetPoseParameter( i );

				engine->Con_NPrintf( line++, "%s: %f", poseName, currentValue );
			}
		}
	}

}


//----------------------------------------------------------------------------------------------------------
/**
 * When bot starts to burn
 */
void Infected::OnIgnite( void )
{
	BaseClass::OnIgnite();

	m_bIsBurning = true;
	m_nSkin += 2;

	m_burningTimer.Start();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we can block the movement of the given bot
 */
bool Infected::IsAbleToBlockMovementOf( const INextBot *botInMotion ) const
{
	// infected never block, just avoid
	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
* Should we ever care about noticing physical contact with this entity?
*/
bool Infected::ShouldTouch( const CBaseEntity *object ) const
{
	if ( IsInCommentaryMode() && object->IsPlayer() && !( ( CBasePlayer * )object )->IsBot() ) //Ignore human controlled survivors in commentary mode
		return false;

	return BaseClass::ShouldTouch( object );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Can we climb onto this entity?
 */
bool Infected::IsAbleToClimbOnto( const CBaseEntity *object ) const
{
	if ( object == NULL )
		return false;

	// don't climb on players
	if ( object->IsPlayer() )
		return false;

	// don't climb on other Infected
	if ( const_cast< CBaseEntity * >( object )->MyCombatCharacterPointer() != NULL )
		return false;

	return INextBot::IsAbleToClimbOnto( object );
}


//----------------------------------------------------------------------------------------------------------
bool Infected::IsAbleToBreak( const CBaseEntity *object ) const
{
	if ( object->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		// only Tanks can break this
		return false;
	}

	return BaseClass::IsAbleToBreak( object );
}


//----------------------------------------------------------------------------------------------------------
/**
 * @todo Remove this hack
 */
ZombieAction *Infected::CreateDeathAction( const CTakeDamageInfo &info )
{
	m_isDying = true;
	return new InfectedDying( info );
}


//--------------------------------------------------------------------------------------------------------
bool Infected::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT ) && ZombieAvoidTeammates.GetBool() )
	{
		if ( !( contentsMask & CONTENTS_SURVIVOR ) )
		{
			return false;
		}
	}

	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
}


//--------------------------------------------------------------------------------------------------------
unsigned int Infected::PhysicsSolidMaskForEntity( void ) const
{
	return MASK_SOLID | CONTENTS_IGNORE_GHOSTS;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Emit a vocal sound effect
 */
void Infected::Vocalize( const char *soundName, bool mustSay )
{
	if ( ZombieMuteInfected.GetBool() )
		return;

	if ( mustSay || m_vocalizeTimer.IsElapsed() )
	{
		if ( MixDynamicMaxCIEmitters.GetInt() < TheDirector->GetMobMaxSize()
		        && MixDynamicCullMaxCIEmitters.GetInt() )
		{
			EmitSound( m_mixDynamicFilter, entindex(), soundName );
		}
		else
		{
			EmitSound( soundName );
		}

		m_vocalizeTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we're in the great outdoors
 */
bool Infected::IsOutside( void ) const
{
	// shoot a ray straight up - if it hits the skybox, we're outside
	trace_t result;
	UTIL_TraceLine( GetPosition(), GetPosition() + Vector( 0, 0, 99999.9f ), MASK_SOLID, this, COLLISION_GROUP_NONE, &result );
	return ( !result.DidHit() || result.surface.flags & SURF_SKY );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if ground is fairly level within the given radius around me
 * Trace 4 vertical hull-quadrants and test their collisions and ground heights and normals
 */
bool Infected::IsGroundLevel( float radius ) const
{
	ZombieBotBody *body = GetBodyInterface();
	return UTIL_IsGroundLevel( radius, GetPosition(), body->GetCrouchHullHeight(), MASK_ZOMBIESOLID, this, IsDebugging( NEXTBOT_DEBUG_ALL ) );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if we stumbling from being shoved
 */
bool Infected::IsStumbling( void ) const
{
	switch ( GetBodyInterface()->GetActivity() )
	{
	case ACT_TERROR_SHOVED_FORWARD:
	case ACT_TERROR_SHOVED_BACKWARD:
	case ACT_TERROR_SHOVED_LEFTWARD:
	case ACT_TERROR_SHOVED_RIGHTWARD:
	case ACT_TERROR_SHOVED_BACKWARD_INTO_WALL:
	case ACT_TERROR_SHOVED_FORWARD_INTO_WALL:
	case ACT_TERROR_SHOVED_LEFTWARD_INTO_WALL:
	case ACT_TERROR_SHOVED_RIGHTWARD_INTO_WALL:
	case ACT_TERROR_SHOVED_BACKWARD_FROM_SIT:
	case ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT:
	case ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT:
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * We've been killed by an ambusher
 */
void Infected::OnAmbushed( CTerrorPlayer *attacker )
{
	if ( !attacker )
		return;

	// Can't ambush headshot-only commons, or fallen survivors
	if ( HasInfectedFlags( INFECTED_FLAG_HEADSHOT_ONLY ) || HasInfectedFlags( INFECTED_FLAG_FALLEN ) )
		return;

	if (!ShouldDoBashSideEffects())
		return;

	m_isAmbushVictim = true;

	// Added this check for NEUTRAL behavior since OnAmbushed is called in several circumstances that are not ambushes.
	// Adding the check here is less impactful than changing all of the inappropriate calls to OnAmbush()
	bool bInfectedIsNeutral = IsNeutral();

	// deal killing damage
	float damage = GetHealth() + 1.0f;
	CTakeDamageInfo info( attacker, attacker, damage, DMG_CLUB );
	OnTakeDamage( info );

	// Tell the Ambush award listener about this kill
	IGameEvent *event = gameeventmanager->CreateEvent( "melee_kill" );
	if ( event )
	{
		event->SetInt( "userid", attacker->GetUserID() );
		event->SetInt( "entityid", entindex() );
		event->SetBool( "ambush", bInfectedIsNeutral );
		gameeventmanager->FireEvent( event );
	}
}


//--------------------------------------------------------------------------------------------------------
const char *Infected::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Infected.%s", baseSound );
	return s_footstepSound;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return the eye position in world space
 */
Vector Infected::EyePosition( void )
{
	return GetBodyInterface()->GetEyePosition();
}


//--------------------------------------------------------------------------------------------------------
void Infected::Event_Killed( const CTakeDamageInfo &info )
{
	if ( ZombieInvulnerability.GetBool() )
		return;

	if ( GetGender() == GENDER_CEDA )
	{
		if( info.GetDamageType() & DMG_BULLET )
		{
			// To be safe, only bullets cause the suit deflation sound.
			EmitSound( "CEDA.suit.deflate" );
		}

		if ( m_nFallenFlags & CEDAGUY_FLAGS_VOMITJAR )
		{
			// Drop a vomit jar
			CTerrorWeapon *pWeapon = (CTerrorWeapon *)CreateEntityByName( WeaponIDToClassname( WEAPON_VOMITJAR ) );
			if ( pWeapon )
			{
				DispatchSpawn( pWeapon );

				pWeapon->SetAbsOrigin( WorldSpaceCenter() );
				pWeapon->Drop( Vector( RandomFloat(-50.0f, 50.0f ), RandomFloat( -50.0f, 50.0f ), 100.0f ) );
				pWeapon->SetRemoveable( false );
				pWeapon->SetSolidFlags( FSOLID_NOT_STANDABLE | FSOLID_TRIGGER | FSOLID_USE_TRIGGER_BOUNDS );
				pWeapon->SetMoveCollide( MOVECOLLIDE_FLY_BOUNCE );
				pWeapon->SetDroppedByInfected( true, GetGender() );
			}			
		}
	}
	else if ( GetGender() == GENDER_RIOT_CONTROL )
	{
		if ( m_nFallenFlags & RIOT_CONTROL_FLAGS_TONFA )
		{
			// Drop a tonfa
			MELEE_WEAPON_INFO_HANDLE hNightstickInfo = g_MeleeWeaponInfoStore.GetInfoHandle( "tonfa" );
			if ( hNightstickInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() )
			{
				CTerrorMeleeWeapon *pNightstick = (CTerrorMeleeWeapon *)CreateEntityByName( "weapon_melee" );	
				if ( pNightstick )
				{
					pNightstick->SetMeleeWeaponInfoHandle( hNightstickInfo );
					DispatchSpawn( pNightstick );

					pNightstick->SetAbsOrigin( WorldSpaceCenter() );
					pNightstick->Drop( Vector( RandomFloat(-50.0f, 50.0f ), RandomFloat( -50.0f, 50.0f ), 100.0f ) );
					pNightstick->SetRemoveable( false );
					pNightstick->SetSolidFlags( FSOLID_NOT_STANDABLE | FSOLID_TRIGGER | FSOLID_USE_TRIGGER_BOUNDS );
					pNightstick->SetMoveCollide( MOVECOLLIDE_FLY_BOUNCE );
				}
			}			
		}
	}

	if ( HasInfectedFlags( INFECTED_FLAG_FALLEN ) )
	{
		// Pop off all his items
		for ( int i = 0; i < MAX_FALLEN_ITEMS; i++ )
		{
			if ( m_nFallenFlags & ( 1 << i ) )
			{
				CTerrorWeapon *pItem = ( CTerrorWeapon *)CreateEntityByName( WeaponIDToClassname( gFallenAttachmentInfo[i].weaponID ) );	
				if ( pItem )
				{
					DispatchSpawn( pItem );

					pItem->SetAbsOrigin( WorldSpaceCenter() );
					pItem->Drop( Vector( RandomFloat(-50.0f, 50.0f ), RandomFloat( -50.0f, 50.0f ), 100.0f ) );
					pItem->SetRemoveable( false );
					pItem->SetSolidFlags( FSOLID_NOT_STANDABLE | FSOLID_TRIGGER | FSOLID_USE_TRIGGER_BOUNDS );
					pItem->SetMoveCollide( MOVECOLLIDE_FLY_BOUNCE );
					pItem->SetDroppedByInfected( true, GetGender() );
				}				
			}
		}
	}

	// increase "danger" around where we died if killed by a Survivor
	if ( info.GetAttacker() != NULL && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
	{
		CNavArea *myArea = GetLastKnownArea();
		if ( myArea )
		{
			const float deathDanger = 1.0f;
			const float dangerRadius = 100.0f;
			const float maxDanger = 10.0f;
			TheTerrorNavMesh()->IncreaseDangerNearby( TEAM_ZOMBIE, deathDanger, myArea, GetAbsOrigin(), dangerRadius, maxDanger );
		}
	}

	if ( GetReservedWandererStatus() )
	{
		// Make sure to un-reserve this infected so the director
		// keeps accurate count.
		SetReservedWandererStatus( false );
	}

	GlowProp()->SetGlowState( GLOWSTATE_OFF );

	TheDirector->OnInfectedKilled( this, info );

	CL4D_GameStats.Event_ActorKilled( this, info );
	BaseClass::Event_Killed( info );
}

//----------------------------------------------------------------------------------------------------------
bool Infected::GetReservedWandererStatus() const
{
	return HasInfectedFlags( INFECTED_FLAG_RESERVED_WANDERER );
}

//----------------------------------------------------------------------------------------------------------
void Infected::SetReservedWandererStatus( bool bShouldBeReserved )
{
	// Ignore requests that do not change my state
	if ( GetReservedWandererStatus() == bShouldBeReserved )
		return;

	if ( bShouldBeReserved )
	{
		AddInfectedFlags( INFECTED_FLAG_RESERVED_WANDERER );
		TheDirector->AddReservedWanderer();
	}
	else
	{
		RemoveInfectedFlags( INFECTED_FLAG_RESERVED_WANDERER );
		TheDirector->SubtractReservedWanderer();
	}
}

//----------------------------------------------------------------------------------------------------------
void Infected::Ignite( float flFlameLifetime, CBaseEntity *pAttacker )
{
	if( HasInfectedFlags( INFECTED_FLAG_FIRE_RESISTANT ) )
		return;

	BaseClass::Ignite( flFlameLifetime, pAttacker );
}

extern ConVar vomitjar_duration_infected_bot;
extern ConVar sv_disable_glow_survivors;

//----------------------------------------------------------------------------------------------------------
void Infected::OnHitByVomitJar( CBaseCombatCharacter *pAttacker )
{
	return Named::Infected_OnHitByVomitJar.Invoke( [&]() -> void
	{
	if ( !IsAlive() )
		return;

	if ( !IsIT() )// Check before m_itTimer is set, because that is what IsIT looks at
	{
		// wake up the horde
		TheNextBots().OnCharacterVomitedUpon( this );
	}

	// victim becomes "it" if vomit hits them at all
	m_itSource = ToTerrorPlayer( pAttacker );
	m_itTimer.Start( vomitjar_duration_infected_bot.GetFloat() );

	// Let's track how many infected we hit with the vomit jar. SI go through a different path (player_now_it event)
	CL4D_GameStats.Event_OnHitByVomitJar( pAttacker );

	if ( !sv_disable_glow_survivors.GetBool() )
	{
		GlowProp()->SetGlowState( GLOWSTATE_ON );

		Color c( 201, 18, 184, 255 );
		GlowProp()->SetGlowColorOverride( c );
	}

	MyNextBotPointer()->OnHitByVomitJar( pAttacker );
	}, this, pAttacker );
}

//----------------------------------------------------------------------------------------------------------
bool Infected::IsUncommonCommon( void )
{
	switch( GetGender() )
	{
	case GENDER_CEDA:
	case GENDER_CLOWN:
	case GENDER_FALLEN:
	case GENDER_RIOT_CONTROL:
	case GENDER_CRAWLER:
	case GENDER_UNDISTRACTABLE:
	case GENDER_JIMMY:
		return true;
		break;
	default:
		return false;
		break;
	}
}

//----------------------------------------------------------------------------------------------------------
void Infected::MakeLowViolence( void )
{
	// Check to see if we're a police officer.
	const char* model_name = STRING( GetModelName() );
	if ( FStrEq( model_name, "models/infected/common_police_male01.mdl" ) )
	{
		// We don't want any police if a low violence client is nearby.
		// Destroy us. (We could change our model here, but having us die will look less jarring.)
		CTakeDamageInfo info( this, this, 2000, DMG_CLUB );
		TakeDamage( info );
	}
}

//--------------------------------------------------------------------------------------------------------
void Infected::IgnoreSurvivorCharacter( SurvivorCharacterType nSurvivorCharacter, float flDuration )
{
	assert( nSurvivorCharacter >= 0 && nSurvivorCharacter < NUM_SURVIVOR_CHARACTERS );

	m_ignoreSurvivorTimer[ nSurvivorCharacter ].Start( flDuration );
}


//--------------------------------------------------------------------------------------------------------
/**
 * How often to update our eye offset
 */
float Infected::GetEyeOffsetUpdateInterval( void ) const
{
	// no need to be faster rate than this, even if attacking
	return RandomFloat( 1.0f, 2.0f );
}

//--------------------------------------------------------------------------------------------------------
Vector Infected::GetAutoAimCenter()
{
	if ( TheDirector->GetChallengeMode()->HeadshotOnly() )
	{
		return EyePosition();
	}
	return BaseClass::GetAutoAimCenter();
}

Vector Infected::BodyTarget( const Vector &posSrc, bool bNoisy )
{
	if ( TheDirector->GetChallengeMode()->HeadshotOnly() )
	{
		return EyePosition();
	}
	return BaseClass::BodyTarget( posSrc, bNoisy );
}


//--------------------------------------------------------------------------------------------------------
// Used when breaking up angles, note we still have to deal with StepSimulation
//--------------------------------------------------------------------------------------------------------
void SendProxy_InfectedAngle( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID )
{
	Infected *entity = ( Infected* )pStruct;
	Assert( entity );

	vec_t const *qa = ( vec_t * )pData;
	vec_t const *ea = entity->GetLocalAngles().Base();

	// Assert its actually an index into m_angRotation if not this won't work
	Assert( ( uintp )qa >= ( uintp )ea && ( uintp )qa < ( uintp )ea + sizeof( QAngle ) );

	QAngle const *a;
	if ( entity->UseStepSimulationNetworkAngles( &a ) )
	{
		pOut->m_Float = anglemod( ( *a )[ qa - ea ] );
	}
	else
	{
		pOut->m_Float = anglemod( *qa );
	}

	Assert( IsFinite( pOut->m_Float ) );
}


//--------------------------------------------------------------------------------------------------------
ConVar ZombieAvoidMaxRange( "z_avoid_max_range", "100", FCVAR_CHEAT );
ConVar ZombieAvoidMinRange( "z_avoid_min_range", "30", FCVAR_CHEAT );
ConVar ZombieAvoidPower( "z_avoid_power", "10", FCVAR_CHEAT );
ConVar ZombieDebugAvoid( "z_debug_avoid", "0", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------
//	Try to keep some "personal space" between ourselves and our nearest neighbors
//----------------------------------------------------------------------------------------------
void AvoidNeighbors( Infected *me, CBaseEntity *victim, PathFollower *pFollowPath )
{
	ILocomotion *mover = me->GetLocomotionInterface();

	const float nearVictimRange = 250.0f;
	if ( mover->IsClimbingOrJumping() || !mover->IsOnGround() || ( victim && me->IsRangeLessThan( victim, nearVictimRange ) ) )
	{
		// no avoidance
		return;
	}

	// don't avoid if we're approaching a bottleneck area or a ladder
	float rangeAlong = 0.0f;
	const float maxLookAheadRange = 750.0f;
	float bottleneckRange = -1.0f;

	// because our path goal may be far ahead of us if the way to there is unobstructed, we
	// need to start looking from the point of the path we are actually standing on
	pFollowPath->MoveCursorToClosestPosition( mover->GetFeet() );

	for( const Path::Segment *s = pFollowPath->GetCursorData().segmentPrior; s && rangeAlong < maxLookAheadRange; s = pFollowPath->NextSegment( s ) )
	{
		// ladders are bottlenecks, too
		if ( s->ladder )
		{
			Vector ladderPos = s->ladder->GetPosAtHeight( mover->GetFeet().z );
			bottleneckRange = ( ladderPos - mover->GetFeet() ).Length();

			if ( ZombieDebugAvoid.GetBool() )
			{
				NDebugOverlay::HorzArrow( me->GetAbsOrigin(), ladderPos, 10.0f, 255, 0, 255, 255, true, 0.1f );
			}

			break;
		}

		// look for approaching bottlenecks 
		TerrorNavArea *area = (TerrorNavArea *)s->area;
		if ( area && area->IsBottleneck() )
		{
			bottleneckRange = sqrt( area->GetDistanceSquaredToPoint( mover->GetFeet() ) );

			if ( ZombieDebugAvoid.GetBool() )
			{
				NDebugOverlay::HorzArrow( me->GetAbsOrigin(), area->GetCenter(), 10.0f, 255, 0, 255, 255, true, 0.1f );
			}

			break;
		}

		rangeAlong += s->length;
	}

	// don't avoid as we approach a bottleneck
	const float approachingBottleneckRange = 300.0f;
	if ( bottleneckRange > 0.0f && bottleneckRange < approachingBottleneckRange )
		return;

	// avoid nearby teammates
	const CUtlVector< CHandle< Infected > > &neighbors = me->GetNeighbors();
	if ( neighbors.Count() == 0 )
		return;

	Vector avoidance = vec3_origin;

	float flMinAvoidDist = ZombieAvoidMinRange.GetFloat();
	float flMaxAvoidDist = ZombieAvoidMaxRange.GetFloat();
	float flMaxAvoidDistSq = flMaxAvoidDist * flMaxAvoidDist;
	float flOORange = 1.0f / ( flMaxAvoidDist - flMinAvoidDist );
	FOR_EACH_VEC( neighbors, it )
	{
		Infected *them = neighbors[ it ];
		if ( them == NULL )
			continue;

		// determine ideal avoidance
		Vector to = them->GetAbsOrigin() - me->GetEntity()->GetAbsOrigin();
		float flDistSq = to.LengthSqr();
		if ( flDistSq >= flMaxAvoidDistSq )
			continue;

		float range = sqrt( flDistSq ) + 0.001f; // avoid divide by zero (MSB)
		to /= range;
		float flAvoidPower = ( range <= flMinAvoidDist ) ? 1.0f : ( flMaxAvoidDist - range ) * flOORange;

		if ( ZombieDebugAvoid.GetBool() )
		{
			NDebugOverlay::HorzArrow( me->GetEntity()->GetAbsOrigin(), them->GetAbsOrigin(), 15.0f * flAvoidPower, 255, 0, 0, 255, true, 0.1f );
		}

		VectorMA( avoidance, -flAvoidPower, to, avoidance );
	}

	if ( avoidance.IsLengthGreaterThan( 1.0f ) )
	{
		avoidance.NormalizeInPlace();
	}

	if ( avoidance != vec3_origin )
	{
		mover->Approach( mover->GetFeet() + ZombieAvoidPower.GetFloat() * avoidance, 1.0f );
	}
}

void Infected::UpdateOnRemove( void )
{
	if ( GetGender() == GENDER_FALLEN )
	{
		TheZombieManager->OnFallenSurvivorRemoved( !IsAlive() );
	}

	BaseClass::UpdateOnRemove();
}

