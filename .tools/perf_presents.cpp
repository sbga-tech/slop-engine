// Extract DXGI Present_Start QPCs for one x64 process, excluding occlusion tests. Used by perf_capture.py.
#include <windows.h>
#include <evntrace.h>
#include <evntcons.h>
#include <cstdio>
#include <cstdlib>

static constexpr GUID kDxgi = { 0xca11c036, 0x0102, 0x4a2d, { 0xa6, 0xad, 0xf0, 0x3c, 0xfe, 0xd5, 0xd3, 0xc9 } };
static constexpr USHORT kPresentStart = 42;
static DWORD s_pid;

static void WINAPI OnEvent( EVENT_RECORD *event )
{
	const EVENT_HEADER &header = event->EventHeader;
	if ( header.ProcessId != s_pid || header.ProviderId != kDxgi || header.EventDescriptor.Id != kPresentStart )
		return;

	// The x64 payload begins with the swapchain pointer, flags and sync interval.
	const DWORD *data = static_cast<const DWORD *>( event->UserData );
	if ( event->UserDataLength >= 16 && !( data[2] & 1 ) )
		printf( "%lld,%lu,%lu,%lu\n", header.TimeStamp.QuadPart, header.ThreadId, data[2], data[3] );
}

int wmain( int argc, wchar_t **argv )
{
	if ( argc != 3 )
		return 1;
	s_pid = wcstoul( argv[1], nullptr, 10 );
	EVENT_TRACE_LOGFILEW log = {};
	log.LogFileName = argv[2];
	log.ProcessTraceMode = PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP;
	log.EventRecordCallback = OnEvent;
	TRACEHANDLE handle = OpenTraceW( &log );
	if ( handle == INVALID_PROCESSTRACE_HANDLE )
		return 2;
	const ULONG status = ProcessTrace( &handle, 1, nullptr, nullptr );
	CloseTrace( handle );
	return status || log.LogfileHeader.EventsLost || log.LogfileHeader.BuffersLost;
}
