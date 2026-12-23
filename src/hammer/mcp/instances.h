#pragma once
// Shared launcher/core instance discovery. This header deliberately has no Source SDK dependencies.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <nlohmann/json.hpp>

namespace sharing {

struct Instance
{
	unsigned long pid = 0;
	unsigned long long started = 0; // Process creation FILETIME, in 100-nanosecond ticks.
	std::wstring pipe, hammer_bin, game_dir, game_name;
	bool headless = false;
	std::vector<std::wstring> maps;
	std::wstring active_map;
};

namespace detail {

class Handle
{
public:
	explicit Handle(HANDLE value = nullptr) : value_(value) {}
	~Handle() { if (value_ && value_ != INVALID_HANDLE_VALUE) CloseHandle(value_); }
	Handle(const Handle &) = delete;
	Handle &operator=(const Handle &) = delete;
	HANDLE get() const { return value_; }
	void close()
	{
		if (value_ && value_ != INVALID_HANDLE_VALUE)
			CloseHandle(value_);
		value_ = nullptr;
	}
private:
	HANDLE value_;
};

[[noreturn]] inline void fail(const char *operation, DWORD error = GetLastError())
{
	throw std::runtime_error(std::string(operation) + " (Win32 error " + std::to_string(error) + ")");
}

inline unsigned long long creation_time(HANDLE process)
{
	FILETIME created{}, exited{}, kernel{}, user{};
	if (!GetProcessTimes(process, &created, &exited, &kernel, &user))
		fail("Reading instance process creation time");
	return (static_cast<unsigned long long>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
}

inline std::wstring directory()
{
	DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
	if (!size)
		throw std::runtime_error("LOCALAPPDATA is unset or empty; set it to the local application data directory");
	std::wstring path(size, L'\0');
	DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", path.data(), size);
	if (!length || length >= size)
		fail("Reading LOCALAPPDATA");
	path.resize(length);
	while (!path.empty() && (path.back() == L'\\' || path.back() == L'/'))
		path.pop_back();
	return path + L"\\hammer_mcp\\instances";
}

inline void ensure_directory(const std::wstring &path)
{
	std::error_code error;
	std::filesystem::path directory(path);
	std::filesystem::create_directories(directory, error);
	if (error)
		throw std::filesystem::filesystem_error(
			"Creating instance registry directory; verify LOCALAPPDATA and directory permissions", directory, error);
}

inline std::size_t root_length(const std::wstring &path)
{
	std::size_t unc = 2;
	if (path.compare(0, 4, L"\\\\?\\") == 0 || path.compare(0, 4, L"\\\\.\\") == 0)
	{
		if (path.size() >= 8 && _wcsnicmp(path.c_str() + 4, L"UNC\\", 4) == 0)
			unc = 8;
		else
			return path.size() >= 7 && path[5] == L':' && path[6] == L'\\' ? 7 : 4;
	}
	else if (path.size() < 2 || path[0] != L'\\' || path[1] != L'\\')
		return path.size() >= 3 && path[1] == L':' && path[2] == L'\\' ? 3 : 1;
	std::size_t server = path.find(L'\\', unc);
	if (server == std::wstring::npos)
		return path.size();
	std::size_t share = path.find(L'\\', server + 1);
	return share == std::wstring::npos ? path.size() : share + 1;
}

inline bool pipe_name(const std::wstring &pipe)
{
	return pipe.size() > 9 && _wcsnicmp(pipe.c_str(), L"\\\\.\\pipe\\", 9) == 0 &&
	       pipe.find(L'\0') == std::wstring::npos;
}

inline bool filename_pid(const wchar_t *name, unsigned long &pid)
{
	unsigned long long value = 0;
	const wchar_t *cursor = name;
	while (*cursor >= L'0' && *cursor <= L'9')
	{
		value = value * 10 + (*cursor++ - L'0');
		if (value > (std::numeric_limits<unsigned long>::max)())
			return false;
	}
	if (cursor == name || _wcsicmp(cursor, L".json") != 0 || value == 0)
		return false;
	pid = static_cast<unsigned long>(value);
	return true;
}

inline bool read_record(const std::wstring &path, std::string &text)
{
	Handle file(CreateFileW(path.c_str(), GENERIC_READ,
	                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
	                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
	if (file.get() == INVALID_HANDLE_VALUE)
		return false; // Another process may have removed/replaced the record during enumeration.
	LARGE_INTEGER size{};
	if (!GetFileSizeEx(file.get(), &size) || size.QuadPart < 0 ||
	    static_cast<unsigned long long>(size.QuadPart) > text.max_size())
		return false;
	text.resize(static_cast<std::size_t>(size.QuadPart));
	std::size_t offset = 0;
	while (offset < text.size())
	{
		DWORD count = static_cast<DWORD>((std::min)(text.size() - offset, static_cast<std::size_t>(MAXDWORD)));
		DWORD received = 0;
		if (!ReadFile(file.get(), text.data() + offset, count, &received, nullptr) || received == 0)
			return false;
		offset += received;
	}
	return true;
}

inline unsigned long long unsigned_value(const nlohmann::json &value)
{
	if (!value.is_number_unsigned() && (!value.is_number_integer() || value.get<long long>() < 0))
		throw std::invalid_argument("Instance integer is invalid");
	return value.get<unsigned long long>();
}

} // namespace detail

inline std::wstring wide(const std::string &text)
{
	if (text.empty())
		return {};
	if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
		throw std::length_error("UTF-8 string is too long");
	int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
	if (!length)
		detail::fail("Decoding UTF-8");
	std::wstring result(length, L'\0');
	if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), length))
		detail::fail("Decoding UTF-8");
	return result;
}

inline std::string utf8(const std::wstring &text)
{
	if (text.empty())
		return {};
	if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
		throw std::length_error("Wide string is too long");
	int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
	if (!length)
		detail::fail("Encoding UTF-8");
	std::string result(length, '\0');
	if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), length, nullptr, nullptr))
		detail::fail("Encoding UTF-8");
	return result;
}

inline std::wstring normalize(const std::wstring &path)
{
	if (path.empty())
		return {};
	if (path.find(L'\0') != std::wstring::npos)
		throw std::invalid_argument("Instance path contains a null character");
	std::wstring separated = path;
	std::replace(separated.begin(), separated.end(), L'/', L'\\');
	DWORD size = GetFullPathNameW(separated.c_str(), 0, nullptr, nullptr);
	if (!size)
		detail::fail("Resolving instance path");
	std::wstring result(size, L'\0');
	DWORD length = GetFullPathNameW(separated.c_str(), size, result.data(), nullptr);
	if (!length || length >= size)
		detail::fail("Resolving instance path");
	result.resize(length);
	std::size_t root = detail::root_length(result);
	while (result.size() > root && result.back() == L'\\')
		result.pop_back();
	int lower_size = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, result.data(),
	                               static_cast<int>(result.size()), nullptr, 0, nullptr, nullptr, 0);
	if (!lower_size)
		detail::fail("Normalizing instance path case");
	std::wstring lower(lower_size, L'\0');
	if (!LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, result.data(), static_cast<int>(result.size()),
	                   lower.data(), lower_size, nullptr, nullptr, 0))
		detail::fail("Normalizing instance path case");
	return lower;
}

inline void remove(unsigned long pid) noexcept
{
	try
	{
		std::wstring path = detail::directory() + L"\\" + std::to_wstring(pid) + L".json";
		DeleteFileW(path.c_str());
	}
	catch (...)
	{
	}
}

inline std::vector<Instance> live_instances()
{
	std::vector<Instance> result;
	std::wstring directory = detail::directory();
	WIN32_FIND_DATAW entry{};
	HANDLE search = FindFirstFileW((directory + L"\\*.json").c_str(), &entry);
	if (search == INVALID_HANDLE_VALUE)
	{
		DWORD error = GetLastError();
		if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
			return result;
		detail::fail("Enumerating instance registry", error);
	}
	struct Search
	{
		HANDLE handle;
		~Search() { FindClose(handle); }
	} search_guard{search};
	do
	{
		unsigned long pid = 0;
		if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !detail::filename_pid(entry.cFileName, pid))
			continue;
		std::string text;
		if (!detail::read_record(directory + L"\\" + entry.cFileName, text))
			continue;
		Instance instance;
		try
		{
			auto record = nlohmann::json::parse(text);
			if (!record.is_object() || detail::unsigned_value(record.at("pid")) != pid)
				throw std::invalid_argument("Instance PID does not match its filename");
			instance.pid = pid;
			instance.started = detail::unsigned_value(record.at("started"));
			instance.pipe = wide(record.at("pipe").get<std::string>());
			instance.hammer_bin = normalize(wide(record.at("hammer_bin").get<std::string>()));
			instance.game_dir = normalize(wide(record.at("game_dir").get<std::string>()));
			instance.game_name = wide(record.at("game_name").get<std::string>());
			instance.headless = record.at("headless").get<bool>();
			instance.active_map = normalize(wide(record.at("active_map").get<std::string>()));
			if (!instance.started || !detail::pipe_name(instance.pipe) || instance.hammer_bin.empty() ||
			    instance.game_name.find(L'\0') != std::wstring::npos || !record.at("maps").is_array())
				throw std::invalid_argument("Instance metadata is invalid");
			for (const auto &map : record.at("maps"))
			{
				auto path = normalize(wide(map.get<std::string>()));
				if (path.empty())
					throw std::invalid_argument("Instance map path is empty");
				instance.maps.push_back(std::move(path));
			}
		}
		catch (const std::bad_alloc &)
		{
			throw;
		}
		catch (const std::exception &)
		{
			remove(pid);
			continue;
		}
		detail::Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid));
		if (!process.get())
		{
			if (GetLastError() == ERROR_INVALID_PARAMETER)
				remove(pid);
			continue; // Access-denied processes are not proven dead and must not be removed.
		}
		if (WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0)
		{
			remove(pid);
			continue;
		}
		if (detail::creation_time(process.get()) != instance.started)
		{
			remove(pid); // PID has been reused since this record was published.
			continue;
		}
		result.push_back(std::move(instance));
	} while (FindNextFileW(search, &entry));
	if (GetLastError() != ERROR_NO_MORE_FILES)
		detail::fail("Enumerating instance registry");
	std::sort(result.begin(), result.end(), [](const Instance &a, const Instance &b) {
		return a.started != b.started ? a.started > b.started : a.pid > b.pid;
	});
	return result;
}

inline void publish(const Instance &instance)
{
	if (!instance.pid || !detail::pipe_name(instance.pipe) || instance.hammer_bin.empty() ||
	    instance.game_name.find(L'\0') != std::wstring::npos)
		throw std::invalid_argument("Cannot publish invalid instance metadata");
	bool own_process = instance.pid == GetCurrentProcessId();
	detail::Handle process(own_process ? nullptr : OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, instance.pid));
	if (!own_process && !process.get())
		detail::fail("Opening instance process");
	unsigned long long started = detail::creation_time(own_process ? GetCurrentProcess() : process.get());
	if (instance.started && instance.started != started)
		throw std::invalid_argument("Instance creation time does not match its process");
	nlohmann::json maps = nlohmann::json::array();
	for (const auto &map : instance.maps)
	{
		if (map.empty())
			throw std::invalid_argument("Cannot publish an empty instance map path");
		maps.push_back(utf8(normalize(map)));
	}
	nlohmann::json record = {
		{"pid", instance.pid}, {"started", started}, {"pipe", utf8(instance.pipe)},
		{"hammer_bin", utf8(normalize(instance.hammer_bin))},
		{"game_dir", utf8(normalize(instance.game_dir))}, {"game_name", utf8(instance.game_name)},
		{"headless", instance.headless}, {"maps", std::move(maps)},
		{"active_map", utf8(normalize(instance.active_map))}
	};
	std::string text = record.dump();
	std::wstring directory = detail::directory();
	detail::ensure_directory(directory);
	std::wstring target = directory + L"\\" + std::to_wstring(instance.pid) + L".json";
	static std::atomic<unsigned long> sequence{0};
	std::wstring temporary = target + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
	                         std::to_wstring(GetCurrentThreadId()) + L"." + std::to_wstring(++sequence) + L".tmp";
	struct Temporary
	{
		const std::wstring &path;
		~Temporary() { DeleteFileW(path.c_str()); }
	} temporary_guard{temporary};
	detail::Handle file(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
	                               FILE_ATTRIBUTE_NORMAL, nullptr));
	if (file.get() == INVALID_HANDLE_VALUE)
		detail::fail("Creating instance registry temporary file");
	std::size_t offset = 0;
	while (offset < text.size())
	{
		DWORD count = static_cast<DWORD>((std::min)(text.size() - offset, static_cast<std::size_t>(MAXDWORD)));
		DWORD written = 0;
		if (!WriteFile(file.get(), text.data() + offset, count, &written, nullptr))
			detail::fail("Writing instance registry");
		if (!written)
			detail::fail("Writing instance registry", ERROR_WRITE_FAULT);
		offset += written;
	}
	if (!FlushFileBuffers(file.get()))
		detail::fail("Flushing instance registry");
	file.close();
	if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		detail::fail("Publishing instance registry");
}

} // namespace sharing
