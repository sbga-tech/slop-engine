//========= Copyright Valve Corporation, All rights reserved. ============//
#ifndef RESTIR_PROP_LIGHTING_H
#define RESTIR_PROP_LIGHTING_H
#pragma once
#include "restir_types.h"
class CReSTIRVulkanDevice;
// Native static-prop vertex/texel RGB (-StaticPropLighting). A .light carries no static-prop data: props take baked
// light from the probes and runtime lights like any model.
bool ReSTIR_ComputeStaticPropLighting( const ReSTIROptions &options, const ReSTIRScene &scene, CReSTIRVulkanDevice &device );
bool ReSTIR_ComputeDetailPropLighting( const ReSTIROptions &options, const ReSTIRScene &scene, CReSTIRVulkanDevice &device );
#endif
