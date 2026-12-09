//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 renderer status and GPU recommendations the client exposes to the gameui graphics options page.
//
//===========================================================================//
#ifndef IGAMECLIENTGRAPHICSDX12_H
#define IGAMECLIENTGRAPHICSDX12_H
#ifdef _WIN32
#pragma once
#endif

#include "interface.h"
#include "renderparm.h"

namespace GpuOptimizedSettings
{
enum Preset_t
{
	PRESET_LOW = 0,
	PRESET_MEDIUM,
	PRESET_HIGH,
	PRESET_ULTRA,
	PRESET_UNKNOWN
};

enum Source_t
{
	SOURCE_DATABASE,
	SOURCE_ESTIMATE,
	SOURCE_INTEGRATED,
	SOURCE_UNKNOWN
};

struct Recommendation_t
{
	char m_szAdapter[512];
	char m_szEntry[128];
	Preset_t m_Preset;
	Source_t m_Source;
};
}

abstract_class IGameClientGraphicsDX12 : public IBaseInterface
{
public:
	// The material system runs the stdshader_dx12 shader DLL.
	virtual bool IsDX12Renderer() = 0;
	// DX12_UPSCALE_CAP_* snapshot of the renderer's provider probes; 0 off DX12.
	virtual int UpscalerCapabilities() = 0;
	virtual void RequestUpscalerCapabilityProbe() = 0;
	// r_upscaler mode can run on this adapter.
	virtual bool IsUpscalerTechniqueAvailable( int mode ) = 0;
	virtual UpscalerDX12NrAvailability_t NrAvailability() = 0;
	// Detected DX12 adapter and its preset; false without an active DX12 adapter.
	virtual bool GetRecommendation( GpuOptimizedSettings::Recommendation_t &out ) = 0;
	// Sets the recommended preset's cvars; false without an active DX12 adapter.
	virtual bool ApplyRecommended() = 0;
};

#define GAMECLIENTGRAPHICSDX12_INTERFACE_VERSION "GameClientGraphicsDX12001"

#endif // IGAMECLIENTGRAPHICSDX12_H
