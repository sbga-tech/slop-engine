 //===== Copyright Âc 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: static_prop - don't move, don't animate, don't do anything.
//			physics_prop - move, take damage, but don't animate
//
//===========================================================================//


#include "cbase.h"
#include "prop_physics2.h"
#include "tier1/tier1.h"
#include "vphysics2_interface.h"
#include "datacache/imdlcache.h"
#include <vphysics2_interface_flags.h>
#include "phzfile.h"
#include "vcollide2.h"

extern IPhysics2World      *g_pPhys2World;
ConVar phys_shoot_torque( "phys_shoot_torque", "100000000" );

ConVar g_cv_phys2_shoot_speed("phys2_shoot_speed", "250");

//bool g_bTestPhysics2PropSphere = false;

void CPhysics2Prop::Spawn( void )
{
	PHYSICS2_DEBUG_CONTEXT( );
	SetNetworkQuantizeOriginAngAngles( true );

	if ( FClassnameIs( this, "physics2_prop" ) )
	{
		SetClassname( "prop_physics2" );
	}
	CBaseEntity::Spawn();
	if ( IsMarkedForDeletion() )
		return;

	const Physics2VCollide_t *pCollision = modelinfo->GetPhysics2VCollide(GetModelIndex());
	uint nShapeCount = pCollision->m_nShapeCount;

	m_pActor = g_pPhys2World->AddActor3( pCollision->m_ppShapes, pCollision->m_ppInertias[0], nShapeCount, GetAbsOrigin(), GetAbsAngles() );
	m_pActor->SetUserData((uintptr_t)static_cast<CBaseEntity*>(this));
	m_pActor->WakeUp();
}

CPhysics2Prop::~CPhysics2Prop()
{
	m_pActor->SetUserData(0);
	g_pPhys2World->Destroy(m_pActor);
}


void CPhysics2Prop::Precache( void )
{
	if ( GetModelName() == NULL_STRING )
	{
		Msg( "%s at (%.3f, %.3f, %.3f) has no model name!\n", GetClassname(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
	}
	else
	{
		PrecacheModel( STRING( GetModelName() ) );
		CBaseEntity::Precache();
	}
}

void CPhysics2Prop::VPhysicsUpdate( IPhysicsObject *pPhysicsNull )
{
	Assert(m_pActor->GetUserData() == (uintptr_t)this);
	SetAbsOrigin(m_pActor->GetPosition());

	QAngle angles;
	QuaternionAngles(m_pActor->GetOrientation(), angles);
	SetAbsAngles(angles);
}




BEGIN_DATADESC( CPhysics2Prop )
END_DATADESC()

// IMPLEMENT_SERVERCLASS_ST( CPhysics2Prop, DT_Physics2Prop )
// END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( prop_physics2, CPhysics2Prop );

CON_COMMAND_F( phys2_shoot, "Shoots a phys2 object.", FCVAR_CHEAT )
{
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
		return ;
	Vector spawnOffset(0,0,24);
	Vector forward;
	commandIssuer->EyeVectors( &forward );

	trace_t tr;
	UTIL_TraceLine( commandIssuer->EyePosition(), commandIssuer->EyePosition() + forward * 100, MASK_ZOMBIESOLID, commandIssuer, COLLISION_GROUP_NONE, &tr );

	
	//CBaseEntity *pTemp = CreateEntityByName("prop_physics2");
	Vector velocity = forward * g_cv_phys2_shoot_speed.GetFloat();
	Vector spawnPos = tr.endpos;
	if ( tr.fraction != 1.0 )
		spawnPos += spawnOffset;

	const char *pModel = "models/props_plants/claypot03.mdl"; //"models/props_crates/supply_crate01.mdl";
	CBaseEntity *pEntity = CBaseEntity::CreateNoSpawn("prop_physics2", spawnPos, QAngle(0,0,0));
	pEntity->SetModelName(/*castable_string_t*/MAKE_STRING(pModel));
	pEntity->Precache();
	pEntity->SetModel(pModel);
	pEntity->Spawn();
	static_cast<CPhysics2Prop*>(pEntity)->m_pActor->SetVelocity(velocity);
}

CON_COMMAND_F( phys_shoot, "Shoots a phys object.", FCVAR_CHEAT )
{
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
		return ;
	Vector spawnOffset(0,0,24);
	Vector forward;
	commandIssuer->EyeVectors( &forward );

	trace_t tr;
	UTIL_TraceLine( commandIssuer->EyePosition(), commandIssuer->EyePosition() + forward * 100, MASK_ZOMBIESOLID, commandIssuer, COLLISION_GROUP_NONE, &tr );
	float flShootSpeed = g_cv_phys2_shoot_speed.GetFloat();

	const char *pModel = "models/props_plants/claypot03.mdl"; //"models/props_crates/supply_crate01.mdl";
	for( int nParam = 1; nParam < args.ArgC(); ++nParam )
	{
		const char *pParam = args[nParam];
		if( !Q_strcmp(pParam, "0") )
		{
			flShootSpeed = 0;
			continue;
		}

		float flTentativeShootSpeed = Q_atof( pParam );
		if( flTentativeShootSpeed != 0 )
		{
			flShootSpeed = flTentativeShootSpeed;
		}
		else
		{
			pModel = args[nParam];
			DevMsg( "Using model \"%s\"\n", pModel );
		}
	}

	//CBaseEntity *pTemp = CreateEntityByName("prop_physics2");
	Vector velocity = forward * flShootSpeed;
	Vector spawnPos = tr.endpos;
	if ( tr.fraction != 1.0 )
	{
		spawnPos += spawnOffset;
	}

	CBaseEntity *pEntity = CBaseEntity::CreateNoSpawn("prop_physics", spawnPos, QAngle(0,0,0));
	pEntity->SetModelName(/*castable_string_t*/MAKE_STRING(pModel));
	pEntity->Precache();
	pEntity->SetModel(pModel);
	pEntity->AddSpawnFlags( SF_PHYSPROP_FORCE_SERVER_SIDE );
	pEntity->Spawn();
	if( IPhysicsObject *pPhysObj = pEntity->VPhysicsGetObject() )
	{
		pPhysObj->AddVelocity( &velocity, NULL );
		pPhysObj->ApplyTorqueCenter( AngularImpulse( 0, 0, phys_shoot_torque.GetFloat() ) );
	}
}

void CollectEntityModelName( const CCommand& args )
{
	CBaseEntity * pEntity = UTIL_GetCommandClient();
	FileHandle_t f = g_pFullFileSystem->Open( "CollectedEntities.txt", "at" );
	if( f != FILESYSTEM_INVALID_HANDLE )
	{
		g_pFullFileSystem->FPrintf( f, "%s\n", pEntity->GetModelName().ToCStr() );
		g_pFullFileSystem->Close( f );
	}
}

static ConCommand collect_entity_model_name( "collect_entity_model_name", CollectEntityModelName, "Collect model names of the entities you're pointing at", FCVAR_CHEAT );

