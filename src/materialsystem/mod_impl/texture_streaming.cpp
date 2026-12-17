// Streams the finer mips of file textures under the video memory budget: textures load coarse, the mips a bound
// texture lacks are read and decoded asynchronously, and the least recently bound ones shrink back when memory runs
// short. Residency changes travel the material queue, so streaming never drains it.
#include "texture_internal.h"
#include "frame_pool.h"
#include "mod_queue.h"
#include "filesystem.h"
#include "materialsystem/shaderapidx12/matsys_backend_dx12.h"
#include "tier0/platform.h"
#include "tier1/convar.h"

#include <algorithm>
#include <new>

namespace materialsystem_mod
{
namespace
{
ConVar mat_texture_streaming( "mat_texture_streaming", "1", 0,
    "Load file textures coarse and stream their finer mips after use. Applies to textures loaded afterwards." );
ConVar mat_texture_stream_budget_mb( "mat_texture_stream_budget_mb", "0", FCVAR_ARCHIVE,
    "Streamed texture pool in MiB. 0 derives it from the DXGI video memory budget." );
ConVar mat_texture_stream_upload_mb( "mat_texture_stream_upload_mb", "32", 0,
    "Streamed mip bytes uploaded per frame, in MiB. Viewmodel textures are not limited." );
ConVar mat_texture_stream_max_requests( "mat_texture_stream_max_requests", "16", 0,
    "Streaming reads in flight. Viewmodel textures are not limited." );
ConVar mat_texture_stream_keep_seconds( "mat_texture_stream_keep_seconds", "10", 0,
    "Seconds a bound texture keeps asking for full resolution." );

constexpr uint64 kMiB = 1024 * 1024;
constexpr uint64 kHeadroom = 64 * kMiB, kHysteresis = 32 * kMiB;
constexpr int kTicksPerSecond = 10;

// One read of file mips [firstMip, firstMip + count). The filesystem worker fills bytes/decoded/ok, then finished.
struct StreamJob
{
	CTexture *texture;
	uint64 revision;
	int firstMip, count, codec;
	bool pinned;
	VtfStreamMip_t mips[16]; // [i] is file mip firstMip + i
	char filename[MAX_PATH];
	FSAsyncControl_t control = nullptr;
	CInterlockedInt finished{ 0 };
	void *bytes = nullptr;
	byte *decoded = nullptr; // Coarsest mip first, packed.
	bool ok = false;

	uint32 DecodedBytes() const
	{
		uint32 total = 0;
		for ( int i = 0; i < count; ++i )
			total += mips[i].m_nDecodedBytes;
		return total;
	}
};

struct Candidate
{
	CTexture *texture;
	int lastBind, top;
	bool pinned;
};

// Main owns the registry, jobs and policy. s_Tick is written on main and read by the recording owner; s_PinDepth
// belongs to the recording owner.
CUtlVector<CTexture *> s_Streamed;
CUtlVector<StreamJob *> s_Jobs;
CUtlVector<Candidate> s_Candidates;
CInterlockedInt s_Tick{ 1 };
int s_PinDepth;
// Extra mips dropped from recently bound, unpinned textures while the pool stays short even without unused ones.
int s_Bias, s_BiasTick;
uint64 s_Pool, s_Projected, s_Usage, s_Budget, s_BackendBytes;

uint64 ResidentBytes( const TextureState &state, int top )
{
	uint64 bytes = 0;
	for ( int mip = top; mip < state.m_Layout.m_nMipCount; ++mip )
		bytes += state.m_Layout.m_Mips[mip].m_nDecodedBytes;
	return bytes;
}

void *AllocateStreamBytes( const char *, unsigned bytes )
{
	return malloc( bytes );
}

// Filesystem worker. Decodes here so main only hands finished mips to the queue.
void ReadStreamComplete( const FileAsyncRequest_t &request, int bytes, FSAsyncStatus_t status )
{
	auto &job = *static_cast<StreamJob *>( request.pContext );
	job.bytes = request.pData;
	const uint32 begin = job.mips[job.count - 1].m_nFileOffset;
	const uint32 end = job.mips[0].m_nFileOffset + job.mips[0].m_nEncodedBytes;
	if ( status == FSASYNC_OK && job.bytes && bytes == static_cast<int>( end - begin ) )
	{
		if ( job.codec == VTF_CODEC_RAW )
		{
			// Uncompressed single-image mips are contiguous: the read already is the packed result.
			job.decoded = static_cast<byte *>( job.bytes );
			job.bytes = nullptr;
			job.ok = true;
		}
		else
		{
			job.decoded = static_cast<byte *>( malloc( job.DecodedBytes() ) );
			job.ok = job.decoded != nullptr;
			byte *out = job.decoded;
			for ( int i = job.count - 1; job.ok && i >= 0; --i )
			{
				const VtfStreamMip_t &mip = job.mips[i];
				job.ok = DecodeVtfChunk( job.codec, static_cast<const byte *>( job.bytes ) + ( mip.m_nFileOffset - begin ),
				    mip.m_nEncodedBytes, out, mip.m_nDecodedBytes );
				out += mip.m_nDecodedBytes;
			}
		}
	}
	job.finished = 1;
}

void DestroyStreamJob( StreamJob *job )
{
	if ( job->control )
		g_pFullFileSystem->AsyncRelease( job->control );
	free( job->bytes );
	free( job->decoded );
	ReleaseTexture( job->texture );
	delete job;
}

void StartStreamJob( CTexture &texture, int firstMip, bool pinned )
{
	auto &state = TextureAccess::Data( texture );
	auto *job = new StreamJob;
	job->texture = &texture;
	job->revision = state.m_Revision;
	job->firstMip = firstMip;
	job->count = state.m_MipBias - firstMip;
	job->codec = state.m_Layout.m_nCodec;
	job->pinned = pinned;
	for ( int i = 0; i < job->count; ++i )
		job->mips[i] = state.m_Layout.m_Mips[firstMip + i];
	TextureFilename( texture, job->filename, sizeof( job->filename ) );
	RetainTexture( &texture );
	state.m_PendingTop = firstMip;
	s_Jobs.AddToTail( job );

	const uint32 begin = job->mips[job->count - 1].m_nFileOffset;
	FileAsyncRequest_t request;
	request.pszFilename = job->filename;
	request.nOffset = static_cast<int>( begin );
	request.nBytes = static_cast<int>( job->mips[0].m_nFileOffset + job->mips[0].m_nEncodedBytes - begin );
	request.flags = FSASYNC_FLAGS_ALLOCNOFREE;
	request.pfnAlloc = AllocateStreamBytes;
	request.pfnCallback = ReadStreamComplete;
	request.pContext = job;
	if ( g_pFullFileSystem->AsyncRead( request, &job->control ) < FSASYNC_OK && !job->finished )
		job->finished = 1;
}

// The producer's view changes with the packet, so GetActualWidth and the replay agree.
void CommitResidency( CTexture &texture, int top, int count, byte *decoded )
{
	auto &state = TextureAccess::Data( texture );
	state.m_MipBias = top;
	state.m_Actual = MipExtent( state.m_Mapping, top );
	state.m_Mips = state.m_AuthoredMips - top;
	const packet::TextureResidency residency{ &texture, top, count, decoded };
	if ( IsRenderOwner() )
	{
		ReplayTextureResidency( residency );
		free( decoded );
		return;
	}
	CFrameSlot &slot = ProducerFrame();
	RetainPacketTexture( slot, &texture );
	if ( decoded )
		slot.Retain( decoded, free );
	new ( AppendPacket( slot, PacketTag::TextureResidency, sizeof( residency ) ) ) packet::TextureResidency( residency );
}

void HarvestJobs()
{
	const uint64 uploadCap = static_cast<uint64>( Max( 1, mat_texture_stream_upload_mb.GetInt() ) ) * kMiB;
	uint64 uploaded = 0;
	for ( int i = 0; i < s_Jobs.Count(); )
	{
		StreamJob *job = s_Jobs[i];
		if ( !job->finished )
		{
			++i;
			continue;
		}
		auto &state = TextureAccess::Data( *job->texture );
		const bool current = state.m_Revision == job->revision && state.m_Streamed && !state.m_Handles.IsEmpty() &&
		    state.m_MipBias == job->firstMip + job->count;
		const uint64 bytes = job->DecodedBytes();
		// Uploads beyond the frame's share wait; one always goes so a single large texture cannot stall.
		if ( current && job->ok && !job->pinned && uploaded && uploaded + bytes > uploadCap )
		{
			++i;
			continue;
		}
		s_Jobs.Remove( i );
		if ( current )
		{
			state.m_PendingTop = -1;
			if ( job->ok )
			{
				uploaded += bytes;
				CommitResidency( *job->texture, job->firstMip, job->count, job->decoded );
				job->decoded = nullptr;
			}
			else
			{
				state.m_StreamFailed = 1;
				WarnTexture( state, "could not read or decode finer mips; keeping the resident ones" );
			}
		}
		DestroyStreamJob( job );
	}
}

int WantedTop( const TextureState &state, int tick, int keep, bool &pinned )
{
	pinned = tick - state.m_BindStamps[1] <= keep;
	if ( pinned )
		return state.m_StreamTop;
	if ( tick - state.m_BindStamps[0] <= keep )
		return Min( state.m_CoarseTop, state.m_StreamTop + s_Bias );
	return state.m_CoarseTop;
}

TextureStreamingStatsDX12 CollectStats( int tick, int keep )
{
	TextureStreamingStatsDX12 stats = {};
	stats.enabled = mat_texture_streaming.GetBool();
	stats.poolAuto = mat_texture_stream_budget_mb.GetInt() <= 0;
	stats.poolKnown = s_Pool != UINT64_MAX;
	stats.poolBytes = stats.poolKnown ? s_Pool : 0;
	stats.residentBytes = s_Projected;
	stats.videoUsage = s_Usage;
	stats.videoBudget = s_Budget;
	stats.textures = s_Streamed.Count();
	for ( CTexture *texture : s_Streamed )
	{
		const auto &state = TextureAccess::Data( *texture );
		stats.full += state.m_MipBias == state.m_StreamTop;
		stats.coarse += state.m_MipBias == state.m_CoarseTop;
		stats.partial += state.m_MipBias != state.m_StreamTop && state.m_MipBias != state.m_CoarseTop;
		stats.pinned += tick - state.m_BindStamps[1] <= keep;
	}
	stats.readsInFlight = s_Jobs.Count();
	stats.bias = s_Bias;
	return stats;
}
} // namespace

bool TextureStreamingEnabled()
{
	return mat_texture_streaming.GetBool();
}

void TrackStreaming( CTexture &texture )
{
	if ( TextureAccess::Data( texture ).m_Streamed && !s_Streamed.HasElement( &texture ) )
		s_Streamed.AddToTail( &texture );
}

void ForgetStreaming( CTexture &texture )
{
	s_Streamed.FindAndFastRemove( &texture );
}

void SetTextureStreamingPinDepth( bool pinned )
{
	s_PinDepth += pinned ? 1 : -1;
	Assert( s_PinDepth >= 0 );
	s_PinDepth = Max( s_PinDepth, 0 );
	if ( HasTextureBackend() )
		TextureBackend().SetTextureStreamingBindState( s_Tick, s_PinDepth > 0 );
}

void ResetTextureStreamingPin()
{
	Assert( s_PinDepth == 0 );
	s_PinDepth = 0;
	if ( HasTextureBackend() )
		TextureBackend().SetTextureStreamingBindState( s_Tick, false );
}

void ReplayTextureResidency( const packet::TextureResidency &residency )
{
	auto &state = TextureAccess::Data( *residency.texture );
	if ( !state.m_Streamed || state.m_Handles.IsEmpty() )
		return;
	shaderapidx12::StreamedMipDX12 mips[16];
	const byte *cursor = residency.decoded;
	for ( int i = residency.count - 1; i >= 0; --i )
	{
		const uint32 size = state.m_Layout.m_Mips[residency.firstMip + i].m_nDecodedBytes;
		mips[i] = { cursor, size };
		cursor += size;
	}
	if ( !TextureBackend().ApplyStreamedResidency( state.m_Handles[0], residency.firstMip, mips, residency.count ) )
		state.m_StreamFailed = 1;
}

void UpdateStreamedTextures()
{
	const int tick = static_cast<int>( Plat_FloatTime() * kTicksPerSecond );
	s_Tick = tick;
	HarvestJobs();

	s_Usage = s_Budget = s_BackendBytes = 0;
	const bool known = HasTextureBackend() &&
	    TextureBackend().QueryTextureStreamingMemory( s_Usage, s_Budget, s_BackendBytes );
	uint64 pool = UINT64_MAX;
	if ( mat_texture_stream_budget_mb.GetInt() > 0 )
		pool = static_cast<uint64>( mat_texture_stream_budget_mb.GetInt() ) * kMiB;
	else if ( known )
	{
		// Everything else (lightmaps, probes, targets, unstreamed textures) is already resident; streaming takes what
		// is left of 7/8 of the budget, as the highres probe pool does, and never competes for that 1/8.
		const uint64 target = s_Budget / 8 * 7;
		const uint64 other = s_Usage > s_BackendBytes ? s_Usage - s_BackendBytes : 0;
		pool = target > other + kHeadroom ? target - other - kHeadroom : 0;
	}
	s_Pool = pool;

	const int keep = Max( 1, static_cast<int>( mat_texture_stream_keep_seconds.GetFloat() * kTicksPerSecond ) );
	uint64 projected = 0;
	for ( int i = s_Streamed.Count() - 1; i >= 0; --i )
	{
		const auto &state = TextureAccess::Data( *s_Streamed[i] );
		if ( !state.m_Streamed || state.m_Handles.IsEmpty() )
		{
			s_Streamed.FastRemove( i );
			continue;
		}
		projected += ResidentBytes( state, state.m_PendingTop >= 0 ? state.m_PendingTop : state.m_MipBias );
	}

	// Over the pool: shrink the least recently bound unpinned textures to what they still want, then raise the bias
	// so recently bound ones want less too.
	if ( projected > pool + kHysteresis )
	{
		s_Candidates.RemoveAll();
		for ( CTexture *texture : s_Streamed )
		{
			const auto &state = TextureAccess::Data( *texture );
			bool pinned;
			const int wanted = WantedTop( state, tick, keep, pinned );
			if ( !pinned && state.m_PendingTop < 0 && !state.m_StreamFailed && state.m_MipBias < wanted )
				s_Candidates.AddToTail( { texture, static_cast<int>( state.m_BindStamps[0] ), wanted, false } );
		}
		std::sort( s_Candidates.begin(), s_Candidates.end(), []( const Candidate &a, const Candidate &b )
		    {
			    return a.lastBind < b.lastBind;
		    } );
		for ( const Candidate &candidate : s_Candidates )
		{
			if ( projected <= pool )
				break;
			const auto &state = TextureAccess::Data( *candidate.texture );
			projected -= ResidentBytes( state, state.m_MipBias ) - ResidentBytes( state, candidate.top );
			CommitResidency( *candidate.texture, candidate.top, 0, nullptr );
		}
		if ( projected > pool && tick != s_BiasTick && s_Bias < 15 )
		{
			++s_Bias;
			s_BiasTick = tick;
		}
	}
	else if ( s_Bias && projected + 4 * kHysteresis < pool && tick - s_BiasTick >= 2 * kTicksPerSecond )
	{
		--s_Bias;
		s_BiasTick = tick;
	}

	// Under the pool: read what bound textures lack, viewmodel textures first, then the most recently bound.
	s_Candidates.RemoveAll();
	for ( CTexture *texture : s_Streamed )
	{
		const auto &state = TextureAccess::Data( *texture );
		bool pinned;
		const int wanted = WantedTop( state, tick, keep, pinned );
		if ( state.m_PendingTop < 0 && !state.m_StreamFailed && wanted < state.m_MipBias )
			s_Candidates.AddToTail( { texture, static_cast<int>( state.m_BindStamps[0] ), wanted, pinned } );
	}
	std::sort( s_Candidates.begin(), s_Candidates.end(), []( const Candidate &a, const Candidate &b )
	    {
		    return a.pinned != b.pinned ? a.pinned : a.lastBind > b.lastBind;
	    } );
	const int maxRequests = Max( 1, mat_texture_stream_max_requests.GetInt() );
	int inFlight = s_Jobs.Count();
	for ( const Candidate &candidate : s_Candidates )
	{
		const auto &state = TextureAccess::Data( *candidate.texture );
		const uint64 cost = ResidentBytes( state, candidate.top ) - ResidentBytes( state, state.m_MipBias );
		if ( !candidate.pinned && ( inFlight >= maxRequests || projected + cost > pool ) )
			continue;
		StartStreamJob( *candidate.texture, candidate.top, candidate.pinned );
		projected += cost;
		++inFlight;
	}
	s_Projected = projected;
}

void ShutdownTextureStreaming()
{
	for ( StreamJob *job : s_Jobs )
	{
		if ( job->control )
			g_pFullFileSystem->AsyncFinish( job->control, true );
		DestroyStreamJob( job );
	}
	s_Jobs.Purge();
	s_Streamed.Purge();
	s_Candidates.Purge();
	s_Bias = s_BiasTick = 0;
}

// Stats are read on the main thread, which also runs the streamer.
void CMaterialSystem::GetTextureStreamingStats( TextureStreamingStatsDX12 &stats )
{
	stats = CollectStats( s_Tick, Max( 1, static_cast<int>( mat_texture_stream_keep_seconds.GetFloat() * kTicksPerSecond ) ) );
}

CON_COMMAND_F( mat_texture_stream_report, "Prints the texture streaming pool and the largest streamed textures", 0 )
{
	const int tick = s_Tick;
	const int keep = Max( 1, static_cast<int>( mat_texture_stream_keep_seconds.GetFloat() * kTicksPerSecond ) );
	const TextureStreamingStatsDX12 stats = CollectStats( tick, keep );
	CUtlVector<CTexture *> largest;
	largest.AddMultipleToTail( s_Streamed.Count(), s_Streamed.Base() );
	std::sort( largest.begin(), largest.end(), []( CTexture *a, CTexture *b )
	    {
		    const auto &x = TextureAccess::Data( *a ), &y = TextureAccess::Data( *b );
		    return ResidentBytes( x, x.m_MipBias ) > ResidentBytes( y, y.m_MipBias );
	    } );
	const double mib = 1.0 / kMiB;
	Msg( "texture streaming: %s, pool %.1f MiB, resident %.1f MiB (backend %.1f MiB), DXGI %.1f / %.1f MiB\n",
	    stats.enabled ? "on" : "off", stats.poolKnown ? stats.poolBytes * mib : -1.0, stats.residentBytes * mib,
	    s_BackendBytes * mib, stats.videoUsage * mib, stats.videoBudget * mib );
	Msg( "  %u textures: %u full, %u coarse, %u partial, %u pinned; %u reads in flight; bias %d\n", stats.textures,
	    stats.full, stats.coarse, stats.partial, stats.pinned, stats.readsInFlight, stats.bias );
	for ( int i = 0; i < largest.Count() && i < 20; ++i )
	{
		const auto &state = TextureAccess::Data( *largest[i] );
		Msg( "  %8.2f MiB  %5dx%-5d of %5dx%-5d  %s%s\n", ResidentBytes( state, state.m_MipBias ) * mib,
		    state.m_Actual.width, state.m_Actual.height, state.m_Mapping.width, state.m_Mapping.height,
		    state.m_Name.Get(), tick - state.m_BindStamps[1] <= keep ? " (pinned)" : "" );
	}
}
} // namespace materialsystem_mod
