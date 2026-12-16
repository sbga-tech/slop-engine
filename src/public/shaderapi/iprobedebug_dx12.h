// Queued main-view marker pass. The probe asset stays on the renderer side.
#pragma once

class Vector;
class VMatrix;
#define PROBE_DEBUG_DX12_INTERFACE_VERSION "ProbeDebugDX12_001"

abstract_class IProbeDebugDX12
{
public:
	virtual void DrawProbeDebug( const Vector &eye, const VMatrix &worldToClip ) = 0;
};
