// Material-system ingress for client-owned scene buffers: small CPU-updated records and GPU-written storage.
#pragma once

#include "imatgpu_dx12.h"
#define MATSCENEUPLOAD_DX12_INTERFACE_VERSION "MatSceneUploadDX12_003"

class IMatSceneUploadDX12
{
public:
	// CPU-backed storage, resolved into a fence-retired upload slice on first read.
	virtual IComputeBuffer *CreateUploadBuffer( uint32 capacity, uint32 stride ) = 0;
	// Copies the records before returning; replay updates the backing data at this
	// ordered position, independently of which name binds a view of the buffer.
	virtual void UpdateUploadBuffer( IComputeBuffer *buffer, const void *data, uint32 count ) = 0;

	// Default-heap storage that shaders read (SRV) and compute shaders write (UAV); also the argument source of
	// IMatRenderContextDX12::DispatchIndirect. Starts zeroed; a device reset (mode change) zeroes it again.
	virtual IComputeBuffer *CreateBuffer( const ComputeBufferDescDX12 &desc ) = 0;
	// Both write at this ordered position, like UpdateUploadBuffer. UpdateBuffer copies count elements to the
	// start of the buffer; ClearBuffer fills every 4-byte word with value.
	virtual void UpdateBuffer( IComputeBuffer *buffer, const void *data, uint32 count ) = 0;
	virtual void ClearBuffer( IComputeBuffer *buffer, uint32 value = 0 ) = 0;
};
