//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"

#if defined ( GAME_DLL )
	#include "effects/inferno.h"
	#define INFERNOCLASS		CInferno
	#define INSECTSWARMCLASS	CInsectSwarm
	#define FIRECRACKERBLASTCLASS	CFireCrackerBlast
#endif

#if defined( CLIENT_DLL )
	#include "effects/clientinferno.h"
	#define INFERNOCLASS		C_Inferno
	#define INSECTSWARMCLASS	C_InsectSwarm
	#define FIRECRACKERBLASTCLASS	C_FireCrackerBlast
#endif

//---------------------------------------------------------
const char *INFERNOCLASS::GetParticleEffectName()
{
	return "molotov_groundfire";
}
#if defined( GAME_DLL )
const char *INFERNOCLASS::GetImpactParticleEffectName()
{
	return "molotov_explosion";
}
#endif

//---------------------------------------------------------
const char *INSECTSWARMCLASS::GetParticleEffectName()
{
	return "spitter_areaofdenial";
}
#if defined( GAME_DLL )
const char *INSECTSWARMCLASS::GetImpactParticleEffectName()
{
	return NULL;
}
#endif

//---------------------------------------------------------
const char *FIRECRACKERBLASTCLASS::GetParticleEffectName()
{
	return "firework_crate_ground_effect";
}
#if defined( GAME_DLL )
const char *FIRECRACKERBLASTCLASS::GetImpactParticleEffectName()
{
	return "firework_crate_explosion_01";
}
#endif
