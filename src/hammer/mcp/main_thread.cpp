#include "mcp/prelude.h"

#include "mcp/main_thread.h"

#include <eh.h>

#include <atomic>
#include <exception>
#include <format>
#include <memory>

#include "mcp/host.h"
#include "mcp/log.h"

namespace mainthread
{
namespace
{
constexpr UINT WM_HMCP_JOB = WM_APP + 0x3A1;

enum class State : int
{
	Pending,
	Running,
	Done,
	Cancelled
};

struct Job
{
	std::function<void()> fn;
	std::atomic<State> state{State::Pending};
	std::exception_ptr error;
	HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	~Job() { CloseHandle(done); }
};

HWND g_wnd = nullptr;
DWORD g_mainThread = 0;

void se_translator(unsigned int code, EXCEPTION_POINTERS *ep)
{
	// Only genuine faults become SehError. Everything else (OutputDebugString notifications, thread-naming
	// exceptions, C++ exceptions thrown inside Hammer or the engine DLLs, ...) is left to its native handler:
	// unwinding Hammer frames for those as C++ exceptions corrupts Hammer's state.
	switch (code)
	{
	case EXCEPTION_ACCESS_VIOLATION:
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
	case EXCEPTION_DATATYPE_MISALIGNMENT:
	case EXCEPTION_FLT_DIVIDE_BY_ZERO:
	case EXCEPTION_FLT_INVALID_OPERATION:
	case EXCEPTION_ILLEGAL_INSTRUCTION:
	case EXCEPTION_IN_PAGE_ERROR:
	case EXCEPTION_INT_DIVIDE_BY_ZERO:
	case EXCEPTION_PRIV_INSTRUCTION:
		throw SehError(std::format("Hammer raised structured exception {:#010x} at {}", code, ep->ExceptionRecord->ExceptionAddress));
	default:
		return;
	}
}

void execute(Job &job)
{
	State expected = State::Pending;
	if (!job.state.compare_exchange_strong(expected, State::Running))
		return; // cancelled by a timed-out caller
	_se_translator_function prev = _set_se_translator(se_translator);
	try
	{
		job.fn();
	}
	catch (...)
	{
		job.error = std::current_exception();
	}
	_set_se_translator(prev);
	job.state = State::Done;
	SetEvent(job.done);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == WM_HMCP_JOB)
	{
		auto holder = reinterpret_cast<std::shared_ptr<Job> *>(lp);
		std::shared_ptr<Job> job = *holder;
		delete holder;
		execute(*job);
		return 0;
	}
	return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace

void init()
{
	g_mainThread = GetCurrentThreadId();
	WNDCLASSW wc = {};
	wc.lpfnWndProc = wnd_proc;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.lpszClassName = L"HammerMcpDispatch";
	RegisterClassW(&wc);
	g_wnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
	if (!g_wnd)
		hlog::error("failed to create dispatch window (error {})", GetLastError());
}

bool is_main() { return GetCurrentThreadId() == g_mainThread; }

void run(const std::function<void()> &fn, unsigned timeout_ms)
{
	if (is_main())
	{
		Job job;
		job.fn = fn;
		execute(job);
		if (job.error)
			std::rethrow_exception(job.error);
		return;
	}
	if (!g_wnd)
		throw std::runtime_error("Hammer UI thread is not ready");

	auto job = std::make_shared<Job>();
	job->fn = fn;
	if (!PostMessageW(g_wnd, WM_HMCP_JOB, 0, reinterpret_cast<LPARAM>(new std::shared_ptr<Job>(job))))
		throw std::runtime_error(std::format("PostMessage to Hammer UI thread failed ({})", GetLastError()));

	DWORD waited = 0;
	for (;;)
	{
		DWORD slice = 5000;
		if (WaitForSingleObject(job->done, slice) == WAIT_OBJECT_0)
			break;
		waited += slice;
		State expected = State::Pending;
		if (waited >= timeout_ms && job->state.compare_exchange_strong(expected, State::Cancelled))
			throw Timeout(std::format("Hammer UI thread did not pick up the request within {} ms (is a modal dialog open?)", timeout_ms));
		if (job->state == State::Running && waited % 30000 == 0)
			hlog::warn("UI-thread job still running after {} s", waited / 1000);
	}
	if (job->error)
		std::rethrow_exception(job->error);
}

void post(std::function<void()> fn)
{
	auto job = std::make_shared<Job>();
	job->fn = std::move(fn);
	if (g_wnd)
		PostMessageW(g_wnd, WM_HMCP_JOB, 0, reinterpret_cast<LPARAM>(new std::shared_ptr<Job>(job)));
}

void pump(unsigned ms)
{
	if (!is_main())
		return;
	DWORD start = GetTickCount();
	do
	{
		host::pump_once();
		if (ms)
			Sleep(1);
	} while (GetTickCount() - start < ms);
}

void drain_pending()
{
	if (!is_main() || !g_wnd)
		return;
	MSG msg;
	while (PeekMessageW(&msg, g_wnd, WM_HMCP_JOB, WM_HMCP_JOB, PM_REMOVE))
		DispatchMessageW(&msg);
}
} // namespace mainthread
