//========= Copyright Valve Corporation, All rights reserved. ============//
// VRAD ReSTIR DLL interface and host orchestration.
#ifndef VRAD_RESTIR_H
#define VRAD_RESTIR_H
#pragma once

#include "restir_types.h"
#include "ivraddll.h"
#include "light_bake_progress.h"

extern ReSTIROptions g_ReSTIROptions;
extern dface_t *g_pFaces; // dfaces or dfaces_hdr for the selected mode

void ReSTIR_EditorProgress( LightBake::Phase phase, unsigned done = 0, unsigned total = 0 );

enum ReSTIRLightOverrideFlags
{
	RESTIR_OVERRIDE_LIGHT = 1,
	RESTIR_OVERRIDE_DISTANCE = 2,
	RESTIR_OVERRIDE_COOKIE = 4,
	RESTIR_OVERRIDE_SHADOW = 8,
	RESTIR_OVERRIDE_INNER_CONE = 16,
	RESTIR_OVERRIDE_DISABLED = 32,
};
// Original entities plus any sidecar-only lights reserved after the BSP ordinals.
int ReSTIR_LightEntityCount();
int ReSTIR_LightOverrideFlags( int entityIndex );
void ReSTIR_UnparseOriginalEntities();

class CReSTIRSceneBuilder;
class CReSTIRVulkanDevice;
class CReSTIRDenoiser;
class CReSTIRStaticPropMgr;

class CVRadRestirDLL : public IVRadDLL
{
public:
	CVRadRestirDLL();
	~CVRadRestirDLL();

	int main( int argc, char **argv ) override;
	bool Init( char const *pFilename ) override;
	void Release() override;
	void GetBSPInfo( CBSPInfo *pInfo ) override;
	bool DoIncrementalLight( char const *pVMFFile ) override;
	bool Serialize() override;
	float GetPercentComplete() override;
	void Interrupt() override;

private:
	bool LoadSelectedBSP( const ReSTIROptions &options );
	int Bake();
	void UnloadSelectedBSP();
	void ClearState();
	CReSTIRVulkanDevice *m_pInterfaceDevice;

	bool m_bFileSystemInitialized;
	bool m_bBSPLoaded;
	bool m_bEditorMapAccess = false;
	bool m_bGpuInitialized;
	bool m_bBakeComplete;
	bool m_bInterrupted;
	float m_flProgress;
};

#endif // VRAD_RESTIR_H
