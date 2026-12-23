// hammer_mcp.exe: connects an MCP client's stdio to the server inside Hammer, starting Hammer when needed.
//
//   hammer_mcp.exe [--attach|--attach-or-launch|--new-instance] [--headless] [--hammer-bin <dir>] [--game <config name|dir>] [--map <file.vmf>] [--log <file>] [hammer args...]
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <stdexcept>
#include <string>
#include <vector>

#include "hammer/mcp/instances.h"

static void Fail(const wchar_t *fmt, ...)
{
	wchar_t buf[2048];
	va_list ap;
	va_start(ap, fmt);
	_vsnwprintf_s(buf, _TRUNCATE, fmt, ap);
	va_end(ap);
	HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
	std::wstring line = L"[hammer_mcp] ";
	line += buf;
	line += L"\n";
	int n = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), nullptr, 0, nullptr, nullptr);
	std::string utf8(n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), utf8.data(), n, nullptr, nullptr);
	DWORD written;
	WriteFile(err, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
}

class Handle
{
public:
	explicit Handle(HANDLE value = nullptr) : value_(value) {}
	~Handle() { if (value_ && value_ != INVALID_HANDLE_VALUE) CloseHandle(value_); }
	Handle(const Handle &) = delete;
	Handle &operator=(const Handle &) = delete;
	HANDLE get() const { return value_; }
private:
	HANDLE value_;
};

[[noreturn]] static void Win32Failure(const char *operation, DWORD error = GetLastError())
{
	throw std::runtime_error(std::string(operation) + " (Win32 error " + std::to_string(error) + ")");
}

class StartupMutex
{
public:
	StartupMutex() : handle_(CreateMutexW(nullptr, FALSE, L"Local\\hammer_mcp.instances.startup"))
	{
		if (!handle_.get())
			Win32Failure("Creating instance startup mutex");
		DWORD result = WaitForSingleObject(handle_.get(), INFINITE);
		if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED)
			Win32Failure("Acquiring instance startup mutex");
		owned_ = true;
	}
	~StartupMutex()
	{
		if (owned_)
			ReleaseMutex(handle_.get());
	}
	void release()
	{
		if (owned_ && !ReleaseMutex(handle_.get()))
			Win32Failure("Releasing instance startup mutex");
		owned_ = false;
	}
private:
	Handle handle_;
	bool owned_ = false;
};

static std::wstring QuoteArg(const std::wstring &arg)
{
	if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos)
		return arg;
	std::wstring out = L"\"";
	for (size_t i = 0; i < arg.size(); ++i)
	{
		size_t backslashes = 0;
		while (i < arg.size() && arg[i] == L'\\')
		{
			++backslashes;
			++i;
		}
		if (i == arg.size())
		{
			out.append(backslashes * 2, L'\\');
			break;
		}
		if (arg[i] == L'"')
			out.append(backslashes * 2 + 1, L'\\');
		else
			out.append(backslashes, L'\\');
		out.push_back(arg[i]);
	}
	out.push_back(L'"');
	return out;
}

static std::wstring ParentDir(const std::wstring &path)
{
	std::wstring p = path;
	while (!p.empty() && (p.back() == L'\\' || p.back() == L'/'))
		p.pop_back();
	size_t slash = p.find_last_of(L"\\/");
	return slash == std::wstring::npos ? p : p.substr(0, slash);
}

static std::wstring FullPath(const std::wstring &path)
{
	if (path.empty())
		return {};
	DWORD size = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
	if (!size)
		Win32Failure("Resolving launcher path");
	std::wstring result(size, L'\0');
	DWORD length = GetFullPathNameW(path.c_str(), size, result.data(), nullptr);
	if (!length || length >= size)
		Win32Failure("Resolving launcher path");
	result.resize(length);
	std::replace(result.begin(), result.end(), L'/', L'\\');
	return result;
}

static bool PathLike(const std::wstring &value)
{
	if (value == L"." || value == L".." || value.find_first_of(L"\\/") != std::wstring::npos ||
	    (value.size() >= 2 && value[1] == L':'))
		return true;
	DWORD attributes = GetFileAttributesW(value.c_str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

struct RelayState
{
	std::atomic<bool> stopped{false};
	HANDLE finished;
};

struct Relay
{
	HANDLE input, output;
	bool pipe_input;
	RelayState *state;
	DWORD error = ERROR_SUCCESS;
};

static BOOL Transfer(HANDLE handle, char *data, DWORD size, DWORD *transferred, bool write, HANDLE event)
{
	OVERLAPPED pending{};
	pending.hEvent = event;
	if (event)
		ResetEvent(event);
	BOOL completed = write ? WriteFile(handle, data, size, transferred, event ? &pending : nullptr) :
	                         ReadFile(handle, data, size, transferred, event ? &pending : nullptr);
	if (!completed && event && GetLastError() == ERROR_IO_PENDING)
		return GetOverlappedResult(handle, &pending, transferred, TRUE);
	return completed;
}

static DWORD WINAPI RelayBytes(void *argument)
{
	auto &relay = *static_cast<Relay *>(argument);
	std::array<char, 64 * 1024> buffer;
	Handle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
	if (!event.get())
		relay.error = GetLastError();
	while (relay.error == ERROR_SUCCESS && !relay.state->stopped.load(std::memory_order_acquire))
	{
		DWORD received = 0;
		if (!Transfer(relay.input, buffer.data(), static_cast<DWORD>(buffer.size()), &received,
		              false, relay.pipe_input ? event.get() : nullptr))
		{
			relay.error = GetLastError();
			break;
		}
		if (!received)
			break;
		DWORD offset = 0;
		while (offset < received && !relay.state->stopped.load(std::memory_order_acquire))
		{
			DWORD written = 0;
			if (!Transfer(relay.output, buffer.data() + offset, received - offset, &written,
			              true, relay.pipe_input ? nullptr : event.get()))
			{
				relay.error = GetLastError();
				break;
			}
			if (!written)
			{
				relay.error = ERROR_WRITE_FAULT;
				break;
			}
			offset += written;
		}
		if (relay.error != ERROR_SUCCESS)
			break;
	}
	relay.state->stopped.store(true, std::memory_order_release);
	SetEvent(relay.state->finished);
	return 0;
}

static bool NormalDisconnect(DWORD error)
{
	return error == ERROR_SUCCESS || error == ERROR_BROKEN_PIPE || error == ERROR_PIPE_NOT_CONNECTED ||
	       error == ERROR_NO_DATA || error == ERROR_HANDLE_EOF || error == ERROR_OPERATION_ABORTED;
}

static int Proxy(HANDLE pipe)
{
	HANDLE input = nullptr, output = nullptr;
	HANDLE self = GetCurrentProcess();
	if (!DuplicateHandle(self, GetStdHandle(STD_INPUT_HANDLE), self, &input, 0, FALSE, DUPLICATE_SAME_ACCESS))
		Win32Failure("Duplicating proxy stdin");
	Handle input_guard(input);
	if (!DuplicateHandle(self, GetStdHandle(STD_OUTPUT_HANDLE), self, &output, 0, FALSE, DUPLICATE_SAME_ACCESS))
		Win32Failure("Duplicating proxy stdout");
	Handle output_guard(output);
	Handle finished(CreateEventW(nullptr, TRUE, FALSE, nullptr));
	if (!finished.get())
		Win32Failure("Creating proxy completion event");
	RelayState state;
	state.finished = finished.get();
	Relay relays[] = {{input, pipe, false, &state}, {pipe, output, true, &state}};
	HANDLE threads[2] = {};
	DWORD thread_count = 0, start_error = ERROR_SUCCESS;
	for (auto &relay : relays)
	{
		HANDLE thread = CreateThread(nullptr, 0, RelayBytes, &relay, 0, nullptr);
		if (!thread)
		{
			start_error = GetLastError();
			break;
		}
		threads[thread_count++] = thread;
	}
	if (start_error == ERROR_SUCCESS)
		WaitForSingleObject(finished.get(), INFINITE);
	state.stopped.store(true, std::memory_order_release);
	if (thread_count)
	{
		// Repeat cancellation to cover the gap between a relay's stop check and its next sync I/O.
		// Neither standard input nor a blocked stdout write may keep the proxy alive after its peer exits.
		do
		{
			for (DWORD i = 0; i < thread_count; ++i)
				CancelSynchronousIo(threads[i]);
			CancelIoEx(pipe, nullptr);
		} while (WaitForMultipleObjects(thread_count, threads, TRUE, 25) != WAIT_OBJECT_0);
		for (DWORD i = 0; i < thread_count; ++i)
			CloseHandle(threads[i]);
	}
	if (start_error != ERROR_SUCCESS)
		Win32Failure("Starting proxy relay", start_error);
	for (const auto &relay : relays)
	{
		if (!NormalDisconnect(relay.error))
		{
			Fail(L"proxy I/O failed (error %lu)", relay.error);
			return 3;
		}
	}
	return 0;
}

struct Connection
{
	HANDLE pipe = INVALID_HANDLE_VALUE;
	DWORD error = ERROR_SUCCESS;
	bool vanished = false;
};

static Connection Connect(const sharing::Instance &instance)
{
	Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, instance.pid));
	if (!process.get())
	{
		DWORD error = GetLastError();
		return {INVALID_HANDLE_VALUE, error, error == ERROR_INVALID_PARAMETER};
	}
	FILETIME created{}, exited{}, kernel{}, user{};
	if (!GetProcessTimes(process.get(), &created, &exited, &kernel, &user))
		return {INVALID_HANDLE_VALUE, GetLastError(), false};
	unsigned long long started = (static_cast<unsigned long long>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
	if (started != instance.started)
		return {INVALID_HANDLE_VALUE, ERROR_SUCCESS, true};
	ULONGLONG deadline = GetTickCount64() + 5000;
	for (;;)
	{
		DWORD status = WaitForSingleObject(process.get(), 0);
		if (status == WAIT_OBJECT_0)
			return {INVALID_HANDLE_VALUE, ERROR_SUCCESS, true};
		if (status == WAIT_FAILED)
			return {INVALID_HANDLE_VALUE, GetLastError(), false};
		HANDLE pipe = CreateFileW(instance.pipe.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
		                          OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (pipe != INVALID_HANDLE_VALUE)
			return {pipe, ERROR_SUCCESS, false};
		DWORD error = GetLastError();
		if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND && error != ERROR_PIPE_BUSY &&
		    error != ERROR_PIPE_NOT_CONNECTED && error != ERROR_NO_DATA)
			return {INVALID_HANDLE_VALUE, error, false};
		if (GetTickCount64() >= deadline)
			return {INVALID_HANDLE_VALUE, ERROR_SEM_TIMEOUT, false};
		WaitNamedPipeW(instance.pipe.c_str(), 100);
		WaitForSingleObject(process.get(), 25);
	}
}

static int TryAttach(const std::vector<sharing::Instance> &instances, const std::wstring &hammer_bin,
                     const std::wstring &game, const std::wstring &map, bool explicit_attach,
                     StartupMutex &startup)
{
	std::wstring normalized_game = sharing::normalize(game);
	bool unavailable = false;
	int passes = explicit_attach && !map.empty() ? 2 : 1;
	for (int pass = 0; pass < passes; ++pass)
	{
		for (const auto &instance : instances)
		{
			if (instance.hammer_bin != hammer_bin)
				continue;
			if (!game.empty() && instance.game_dir != normalized_game &&
			    CompareStringOrdinal(instance.game_name.c_str(), -1, game.c_str(), -1, TRUE) != CSTR_EQUAL)
				continue;
			bool matching_map = !map.empty() && std::find(instance.maps.begin(), instance.maps.end(), map) != instance.maps.end();
			if ((!map.empty() && (pass == 0) != matching_map) || (map.empty() && !explicit_attach))
				continue;
			Connection connection = Connect(instance);
			if (connection.vanished)
			{
				sharing::remove(instance.pid);
				Fail(L"instance %lu exited during attach discovery; trying another instance", instance.pid);
				continue;
			}
			if (connection.pipe == INVALID_HANDLE_VALUE)
			{
				Fail(L"cannot attach to live instance %lu (error %lu)", instance.pid, connection.error);
				unavailable = true;
				continue;
			}
			Handle pipe(connection.pipe);
			Fail(L"attaching to Hammer instance %lu%s", instance.pid, matching_map ? L" with the requested map" : L"");
			startup.release();
			return Proxy(pipe.get());
		}
	}
	// Do not silently start a second Hammer for a map whose live owner could not be reached.
	return unavailable ? 3 : -1;
}

static int Launch(const std::wstring &exe, std::wstring command_line, const std::wstring &directory, bool headless,
                  StartupMutex &startup)
{
	STARTUPINFOW info{sizeof(info)};
	std::wstring desktop_name = L"hammer_mcp." + std::to_wstring(GetCurrentProcessId());
	if (headless)
	{
		// Windows on a desktop that is never shown are real windows to Hammer and the renderer.
		// The desktop lives until this handle and Hammer's windows are gone.
		if (!CreateDesktopW(desktop_name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr))
			Win32Failure("Creating the headless desktop");
		info.lpDesktop = desktop_name.data();
	}
	PROCESS_INFORMATION process{};
	if (!CreateProcessW(exe.c_str(), command_line.data(), nullptr, nullptr, FALSE, 0, nullptr, directory.c_str(), &info, &process))
		Win32Failure("Starting Hammer");
	CloseHandle(process.hThread);
	Handle hammer(process.hProcess);

	Connection connection;
	do
	{
		for (const auto &instance : sharing::live_instances())
			if (instance.pid == process.dwProcessId)
				connection = Connect(instance);
	} while (connection.pipe == INVALID_HANDLE_VALUE && WaitForSingleObject(hammer.get(), 50) == WAIT_TIMEOUT);
	if (connection.pipe == INVALID_HANDLE_VALUE)
	{
		Fail(L"Hammer exited while starting");
		return 3;
	}
	// The published instance already claims the startup map.
	startup.release();
	int result;
	{
		Handle pipe(connection.pipe);
		result = Proxy(pipe.get());
	}
	// Hammer closes with its last client and withdraws its record first. Leave only once it has released its files.
	for (int i = 0; i < 40; ++i)
	{
		const auto instances = sharing::live_instances();
		if (std::none_of(instances.begin(), instances.end(), [&](const auto &instance) { return instance.pid == process.dwProcessId; }))
		{
			WaitForSingleObject(hammer.get(), 30000);
			break;
		}
		Sleep(25);
	}
	return result;
}

static void PrintUsage()
{
	Fail(L"usage: hammer_mcp.exe [--attach|--attach-or-launch|--new-instance] [--headless] [--hammer-bin <dir>] [--game <config name|dir>] [--map <file.vmf>] [--log <file>] [hammer args...]");
}

static int Run(int argc, wchar_t **argv)
{
	std::wstring hammerBin;
	std::wstring mapPath;
	std::wstring logFile;
	std::wstring gameConfig;
	bool headless = false;
	bool explicitAttach = false;
	bool newInstance = false;
	std::vector<std::wstring> forward;

	if (DWORD size = GetEnvironmentVariableW(L"HAMMER_MCP_BIN", nullptr, 0))
	{
		hammerBin.resize(size);
		hammerBin.resize(GetEnvironmentVariableW(L"HAMMER_MCP_BIN", hammerBin.data(), size));
	}
	else
	{
		std::wstring self(32768, L'\0');
		self.resize(GetModuleFileNameW(nullptr, self.data(), (DWORD)self.size()));
		hammerBin = ParentDir(self);
	}

	for (int i = 1; i < argc; ++i)
	{
		std::wstring a = argv[i];
		auto needValue = [&](const wchar_t *name) -> std::wstring {
			if (i + 1 >= argc)
			{
				Fail(L"%s requires a value", name);
				PrintUsage();
				ExitProcess(2);
			}
			return argv[++i];
		};
		if (a == L"--headless")
			headless = true;
		else if (a == L"--hammer-bin")
			hammerBin = needValue(L"--hammer-bin");
		else if (a == L"--attach" || a == L"--attach-or-launch")
			explicitAttach = true;
		else if (a == L"--new-instance")
			newInstance = true;
		else if (a == L"--game")
			gameConfig = needValue(L"--game");
		else if (a == L"--map")
			mapPath = FullPath(needValue(L"--map"));
		else if (a == L"--log")
			logFile = FullPath(needValue(L"--log"));
		else if (a == L"--help" || a == L"-h")
		{
			PrintUsage();
			return 0;
		}
		else
			forward.push_back(a);
	}

	// Config names remain names. Resolve path-like selectors while still in the caller's directory.
	if (!gameConfig.empty() && PathLike(gameConfig))
		gameConfig = FullPath(gameConfig);

	hammerBin = FullPath(hammerBin);
	while (hammerBin.size() > 3 && (hammerBin.back() == L'\\' || hammerBin.back() == L'/'))
		hammerBin.pop_back();

	const std::wstring hammerExe = hammerBin + L"\\hammer.exe";
	if (GetFileAttributesW(hammerExe.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		Fail(L"hammer.exe not found in %s; pass --hammer-bin or set HAMMER_MCP_BIN", hammerBin.c_str());
		return 2;
	}

	StartupMutex startup;
	if (newInstance)
		Fail(L"--new-instance requested; launching an independent Hammer instance");
	else
	{
		auto instances = sharing::live_instances();
		if (explicitAttach || !mapPath.empty())
		{
			int result = TryAttach(instances, sharing::normalize(hammerBin), gameConfig,
			                       sharing::normalize(mapPath), explicitAttach, startup);
			if (result >= 0)
				return result;
			Fail(L"no matching live instance; launching Hammer");
		}
		else
			Fail(L"no attach or map request; launching Hammer");
	}

	std::wstring commandLine = QuoteArg(hammerExe) + L" -mcp_owned";
	if (headless)
		commandLine += L" -mcp_headless";
	if (!logFile.empty())
		commandLine += L" -mcp_log " + QuoteArg(logFile);
	if (!gameConfig.empty())
		commandLine += L" -game " + QuoteArg(gameConfig);
	for (const auto &argument : forward)
		commandLine += L' ' + QuoteArg(argument);
	if (!mapPath.empty())
		commandLine += L' ' + QuoteArg(mapPath);
	return Launch(hammerExe, commandLine, hammerBin, headless, startup);
}

int wmain(int argc, wchar_t **argv)
{
	try
	{
		return Run(argc, argv);
	}
	catch (const std::exception &error)
	{
		Fail(L"%hs", error.what());
		return 3;
	}
}
