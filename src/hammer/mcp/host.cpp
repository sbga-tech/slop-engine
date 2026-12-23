#include "mcp/prelude.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <format>
#include <mutex>
#include <vector>

#include <shellapi.h>

#include "tier0/icommandline.h"

#include "mcp/core.h"
#include "mcp/automation.h"
#include "mcp/game_config.h"
#include "mcp/host.h"
#include "mcp/instances.h"
#include "mcp/log.h"
#include "mcp/main_thread.h"
#include "mcp/server.h"
#include "mcp/tools.h"

namespace
{
bool g_started = false, g_owned = false, g_headless = false;
std::atomic<bool> g_ready{false};
HANDLE g_readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
std::atomic<HWND> g_mainWindow{nullptr};
std::atomic<bool> g_exiting{false};
UINT_PTR g_registryTimer = 0;
sharing::Instance g_instance; // UI thread only

void CALLBACK registry_timer(HWND, UINT, UINT_PTR, DWORD)
{
	try { host::refresh_instance(); }
	catch (const std::exception &error) { hlog::error("cannot update instance registry: {}", error.what()); }
}

// Published before Hammer opens it, so that a second hammer_mcp --map <file> attaches here.
std::wstring startup_map()
{
	std::wstring map;
	int count = 0;
	if (wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count))
	{
		for (int i = 1; i < count; ++i)
			if (arguments[i][0] != L'-' && _wcsicmp(std::filesystem::path(arguments[i]).extension().c_str(), L".vmf") == 0)
				map = arguments[i];
		LocalFree(arguments);
	}
	return map;
}
} // namespace

namespace host
{
void start()
{
	if (g_started || APP()->IsFoundryMode() || CommandLine()->CheckParm("-nomcp")) return;
	g_owned = CommandLine()->CheckParm("-mcp_owned") != nullptr;
	g_headless = CommandLine()->CheckParm("-mcp_headless") != nullptr;
	if (const char *log = CommandLine()->ParmValue("-mcp_log"))
		hlog::init(std::filesystem::path(log).c_str());
	mainthread::init();
	hm::gameconfig::initialize();
	if (g_headless) automation::watch_headless();
	try
	{
		mcp::start_server();
		g_started = true;
		g_instance.pid = GetCurrentProcessId();
		g_instance.pipe = mcp::pipe_name();
		g_instance.hammer_bin = sharing::normalize(sharing::wide(hammer_bin()));
		g_instance.headless = g_headless;
		if (const auto map = startup_map(); !map.empty())
		{
			g_instance.active_map = sharing::normalize(map);
			g_instance.maps.push_back(g_instance.active_map);
		}
		sharing::publish(g_instance);
	}
	catch (const std::exception &error)
	{
		hlog::error("MCP server is unavailable: {}", error.what());
		stop();
	}
}

void main_loop_started()
{
	if (!g_started) return;
	hm::gameconfig::set_active();
	g_mainWindow = ::GetMainWnd()->GetSafeHwnd();
	g_ready = true;
	registry_timer(nullptr, 0, 0, 0);
	g_registryTimer = SetTimer(nullptr, 0, 500, registry_timer);
	SetEvent(g_readyEvent);
	hlog::info("Hammer is ready");
}

void stop()
{
	if (g_registryTimer) KillTimer(nullptr, g_registryTimer);
	g_registryTimer = 0;
	sharing::remove(GetCurrentProcessId());
	mcp::stop_server();
	g_ready = false;
	g_started = false;
}

bool owned() { return g_owned; }
bool headless() { return g_headless; }
bool ready() { return g_ready; }

bool wait_ready(unsigned timeout_ms)
{
	WaitForSingleObject(g_readyEvent, timeout_ms);
	return g_ready;
}

std::string hammer_bin()
{
	std::wstring path(32768, L'\0');
	path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
	return sharing::utf8(std::filesystem::path(path).parent_path().wstring());
}

void *main_hwnd() { return g_mainWindow; }

void pump_once()
{
	APP()->RunFrame();
	MSG msg;
	while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
	{
		if (msg.message == WM_QUIT)
		{
			PostQuitMessage(static_cast<int>(msg.wParam)); // for the real main loop
			break;
		}
		if (!APP()->HammerPreTranslateMessage(&msg))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
	APP()->HammerOnIdle(0);
}

void request_exit()
{
	// From here on no client can join, and hammer_mcp.exe waits for the process to end.
	g_exiting = true;
	sharing::remove(GetCurrentProcessId());
	if (g_ready)
	{
		PostMessage(g_mainWindow, WM_CLOSE, 0, 0);
		return;
	}
	ExitProcess(0);
}

void refresh_instance()
{
	if (!g_ready || g_exiting) return;
	auto updated = g_instance;
	updated.maps.clear();
	updated.active_map.clear();
	for (auto *doc : hm::doc::all())
	{
		const auto path = hm::doc::path(doc);
		if (path.empty()) continue;
		updated.maps.push_back(sharing::normalize(sharing::wide(path)));
		if (doc == hm::doc::active()) updated.active_map = updated.maps.back();
	}
	std::sort(updated.maps.begin(), updated.maps.end());
	updated.maps.erase(std::unique(updated.maps.begin(), updated.maps.end()), updated.maps.end());
	if (const auto config = hm::gameconfig::snapshot().active_config)
	{
		updated.game_dir = sharing::normalize(sharing::wide(config->game_dir));
		updated.game_name = sharing::wide(config->name);
	}
	if (updated.maps == g_instance.maps && updated.active_map == g_instance.active_map &&
	    updated.game_dir == g_instance.game_dir && updated.game_name == g_instance.game_name)
		return;
	sharing::publish(updated);
	g_instance = std::move(updated);
}

MapPathGuard::MapPathGuard(const std::string &path)
{
	HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\hammer_mcp.map_paths");
	if (!mutex)
		throw mcp::ToolError("Cannot coordinate map ownership between Hammer instances.");
	const DWORD waited = WaitForSingleObject(mutex, INFINITE);
	if (waited != WAIT_OBJECT_0 && waited != WAIT_ABANDONED)
	{
		CloseHandle(mutex);
		throw mcp::ToolError("Cannot lock map ownership between Hammer instances.");
	}
	mutex_ = mutex;
	try
	{
		const auto normalized = sharing::normalize(sharing::wide(path));
		for (const auto &instance : sharing::live_instances())
			if (instance.pid != GetCurrentProcessId() &&
			    std::find(instance.maps.begin(), instance.maps.end(), normalized) != instance.maps.end())
				throw mcp::ToolError(std::format(
				    "Map is already open in Hammer instance pid {}. Relaunch with --map \"{}\" to attach to that instance instead.",
				    instance.pid, path));
	}
	catch (...)
	{
		ReleaseMutex(mutex);
		CloseHandle(mutex);
		mutex_ = nullptr;
		throw;
	}
}

MapPathGuard::~MapPathGuard()
{
	if (mutex_)
	{
		ReleaseMutex(static_cast<HANDLE>(mutex_));
		CloseHandle(static_cast<HANDLE>(mutex_));
	}
}
} // namespace host
