#include "mcp/prelude.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "mcp/core.h"
#include "mcp/organize.h"
#include "mcp/automation.h"
#include "mcp/main_thread.h"
#include "mcp/tools.h"

namespace
{
namespace fs = std::filesystem;
constexpr unsigned kDefaultTimeout = 3600000;

class Handle
{
public:
	Handle() = default;
	explicit Handle(HANDLE h) : m_handle(h) {}
	~Handle() { reset(); }
	Handle(const Handle &) = delete;
	Handle &operator=(const Handle &) = delete;
	HANDLE get() const { return m_handle; }
	void reset(HANDLE h = nullptr)
	{
		if (m_handle && m_handle != INVALID_HANDLE_VALUE)
			CloseHandle(m_handle);
		m_handle = h;
	}

private:
	HANDLE m_handle = nullptr;
};

std::string win_error(const char *operation, DWORD error = GetLastError())
{
	return std::string(operation) + " failed (Windows error " + std::to_string(error) + ").";
}

// Config paths and Hammer's document paths use the native narrow Windows encoding.
std::wstring wide(const std::string &s)
{
	if (s.empty())
		return {};
	int count = MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
	if (!count)
		throw mcp::ToolError(win_error("Converting a compiler argument"));
	std::wstring out(count, L'\0');
	MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), out.data(), count);
	return out;
}

std::string output_utf8(const std::string &s)
{
	if (s.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0))
		return s;
	auto w = wide(s);
	int count = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
	std::string out(count, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), count, nullptr, nullptr);
	return out;
}

std::string lower(std::string s)
{
	for (char &c : s)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

void reject_nul(const std::string &s, const char *name)
{
	if (s.find('\0') != std::string::npos)
		throw mcp::ToolError(std::string(name) + " must not contain a NUL character.");
}

fs::path absolute_path(const std::string &s, const char *name)
{
	reject_nul(s, name);
	if (s.empty())
		throw mcp::ToolError(std::string(name) + " is empty. Set it in Hammer's game configuration.");
	std::error_code error;
	auto path = fs::absolute(fs::path(s), error).lexically_normal();
	if (error)
		throw mcp::ToolError(std::string("Cannot resolve ") + name + ": " + error.message());
	return path;
}

bool regular_file(const fs::path &path)
{
	std::error_code error;
	bool found = fs::is_regular_file(path, error);
	if (error && error != std::errc::no_such_file_or_directory)
		throw mcp::ToolError("Cannot inspect " + path.string() + ": " + error.message());
	return found;
}

void require_directory(const fs::path &path, const char *name)
{
	std::error_code error;
	if (!fs::is_directory(path, error))
		throw mcp::ToolError(std::string(name) + " is not an accessible directory: " + path.string() + ". Correct Hammer's game configuration.");
}


bool inside_directory(const fs::path &path, const fs::path &directory)
{
	std::error_code error;
	const auto parent = fs::canonical(directory, error);
	if (error)
		throw mcp::ToolError("Cannot resolve GameDir: " + error.message());
	const auto child = fs::weakly_canonical(path, error);
	if (error)
		throw mcp::ToolError("Cannot resolve BSPDir: " + error.message());
	auto part = child.begin();
	for (const auto &component : parent)
	{
		if (part == child.end() ||
		    CompareStringOrdinal(component.c_str(), -1, part->c_str(), -1, TRUE) != CSTR_EQUAL)
			return false;
		++part;
	}
	return part != child.end();
}

void prepare_bsp_directory(const fs::path &path, const fs::path &game_dir, bool create)
{
	std::error_code error;
	const auto status = fs::status(path, error);
	if (fs::is_directory(status))
		return;
	if ((error && error != std::errc::no_such_file_or_directory) ||
	    fs::exists(status) || !inside_directory(path, game_dir))
		require_directory(path, "BSPDir");
	if (!create)
		return;
	if (!fs::create_directories(path, error) && error)
		throw mcp::ToolError("Cannot create BSPDir " + path.string() + ": " + error.message());
	require_directory(path, "BSPDir");
}
void remove_stale(const fs::path &path)
{
	std::error_code error;
	fs::remove(path, error);
	if (error)
		throw mcp::ToolError("Cannot remove stale compile output " + path.string() + ": " + error.message());
}

using Macros = std::map<std::string, std::string>;

bool macro_char(char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

std::string expand(std::string text, const Macros &macros)
{
	for (int depth = 0; depth < 16; ++depth)
	{
		if (text.find_first_of("$%") == std::string::npos)
			return text;
		std::string out;
		out.reserve(text.size());
		bool replaced = false;
		for (size_t i = 0; i < text.size();)
		{
			if (text[i] == '$')
			{
				const bool braced = i + 1 < text.size() && text[i + 1] == '{';
				size_t start = i + (braced ? 2 : 1), end = start;
				while (end < text.size() && macro_char(text[end]))
					++end;
				if (start == end || (braced && (end == text.size() || text[end] != '}')))
					throw mcp::ToolError("Invalid compile macro in: " + text);
				auto name = lower(text.substr(start, end - start));
				auto it = macros.find(name);
				if (it == macros.end())
					throw mcp::ToolError("Unknown compile macro $" + name + ". Use $path, $file, $ext, $gamedir, $bspdir, $bsp_exe, $vis_exe or $light_exe.");
				out += it->second;
				i = end + (braced ? 1 : 0);
				replaced = true;
			}
			else if (text[i] == '%' && text.find('%', i + 1) != std::string::npos)
			{
				size_t end = text.find('%', i + 1);
				auto name = text.substr(i + 1, end - i - 1);
				DWORD count = GetEnvironmentVariableA(name.c_str(), nullptr, 0);
				if (!count)
					throw mcp::ToolError("Undefined environment variable in compile path or argument: %" + name + "%.");
				std::string value(count, '\0');
				DWORD written = GetEnvironmentVariableA(name.c_str(), value.data(), count);
				if (!written || written >= count)
					throw mcp::ToolError("Cannot expand environment variable %" + name + "%.");
				value.resize(written);
				out += value;
				i = end + 1;
				replaced = true;
			}
			else
				out += text[i++];
		}
		if (!replaced)
			return text;
		text = std::move(out);
	}
	throw mcp::ToolError("Compile configuration contains recursive macros.");
}

std::vector<std::string> extra_args(const mcp::json &args, const char *name)
{
	std::vector<std::string> out;
	if (!mcp::args::has(args, name))
		return out;
	const auto &values = args.at(name);
	if (!values.is_array())
		throw mcp::ToolError(std::string(name) + " must be an array of strings, one entry per argument (without shell quoting).");
	out.reserve(values.size());
	for (const auto &value : values)
	{
		if (!value.is_string())
			throw mcp::ToolError(std::string(name) + " must contain only strings.");
		out.push_back(value.get<std::string>());
		reject_nul(out.back(), name);
	}
	return out;
}

// CommandLineToArgvW / CRT quoting, including backslashes before quotes and at the end.
std::wstring quote(const std::wstring &arg)
{
	std::wstring out = L"\"";
	size_t slashes = 0;
	for (wchar_t c : arg)
	{
		if (c == L'\\')
			++slashes;
		else
		{
			out.append(slashes * (c == L'"' ? 2 : 1), L'\\');
			slashes = 0;
			if (c == L'"')
				out += L'\\';
			out += c;
		}
	}
	out.append(slashes * 2, L'\\');
	out += L'"';
	return out;
}

void write_log(std::ofstream &log, const std::string &text)
{
	log.write(text.data(), static_cast<std::streamsize>(text.size()));
	if (!log)
		throw mcp::ToolError("Cannot write the compile log. Check free disk space and file permissions.");
}

struct Stage
{
	std::string name;
	fs::path exe;
	std::vector<std::string> args;
	bool enabled = true;
	std::string status = "pending", reason, error, pending_output;
	mcp::json exit_code = nullptr;
	ULONGLONG duration_ms = 0;
	bool leaked = false;
	mcp::json problems = mcp::json::array();
	std::map<std::string, size_t> problem_lines;
	std::vector<std::string> notes;
	std::vector<std::string> last_lines; // the tools print why they stop right before exiting
	bool lights_found = false;

	void add_problem(const std::string &severity, const std::string &text)
	{
		auto [it, inserted] = problem_lines.emplace(text, problems.size());
		if (inserted)
			problems.push_back({{"stage", name}, {"severity", severity}, {"text", text}});
		else
		{
			auto &problem = problems[it->second];
			problem["count"] = problem.value("count", 1) + 1;
		}
	}

	void add_note(std::string text)
	{
		if (std::find(notes.begin(), notes.end(), text) == notes.end())
			notes.push_back(std::move(text));
	}

	mcp::json json(bool verbose) const
	{
		mcp::json result = {{"name", name}, {"status", status}, {"exit_code", exit_code}, {"duration_ms", duration_ms}};
		if (!reason.empty())
			result["reason"] = reason;
		if (!error.empty())
			result["error"] = error;
		if (verbose)
		{
			result["exe"] = exe.string();
			result["args"] = args;
			result["cwd"] = exe.parent_path().string();
		}
		return result;
	}
};

void parse_output_line(Stage &stage, std::string text)
{
	// Source embeds console controls (notably "ERROR\a:") in diagnostic text.
	// Preserve them in the log, but strip them before classification and JSON output.
	text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) {
		return c < 32 && c != '\t';
	}), text.end());
	const auto first = text.find_first_not_of(" \t");
	if (first == std::string::npos)
		return;
	text.erase(0, first);
	text.erase(text.find_last_not_of(" \t") + 1);
	if (stage.last_lines.size() == 4)
		stage.last_lines.erase(stage.last_lines.begin());
	stage.last_lines.push_back(output_utf8(text));
	const auto normalized = lower(text);
	const bool leak = normalized.find("**** leaked ****") != std::string::npos ||
	                  normalized.find("--- map leaked ---") != std::string::npos ||
	                  normalized.find("areaportal leak") != std::string::npos ||
	                  normalized.rfind("entity ", 0) == 0 && normalized.find("leaked!") != std::string::npos;
	if (leak)
		stage.leaked = true;
	// These diagnostics describe SDK/game configuration, not defects in this map.
	// ReSTIR tries its default lights.rad even when an explicit -lights file exists.
	const bool instance_config = stage.name == "vbsp" &&
	    (normalized.starts_with("could not locate 'gamedata' key in ") ||
	     normalized.starts_with("could not locate gamedata file ") ||
	     normalized.starts_with("could not locate gameinfo.txt for instance remapping at "));
	const bool filters = normalized.find("dispfilters.txt") != std::string::npos &&
	    (normalized.find("couldn't load filter file ") != std::string::npos ||
	     normalized.find("could not load filter file ") != std::string::npos);
	const bool default_texlights = stage.name.starts_with("vrad_restir") &&
	    (normalized == "could not find lights.rad in lights.rad." ||
	     normalized.find("couldn't open texlight file") != std::string::npos &&
	         (!stage.lights_found ||
	          normalized.find(lower((stage.exe.parent_path() / "lights.rad").string())) != std::string::npos));
	const bool steam = normalized.starts_with("can't find steam.dll");
	if (instance_config || filters || default_texlights || steam)
	{
		stage.add_note(output_utf8(text));
		return;
	}
	// The text pipe does not carry Source spew levels. Recognize diagnostic wording,
	// not arbitrary "error"/"warning" substrings in map paths or material names.
	const bool error_prefix = normalized.rfind("error", 0) == 0 &&
	                          (normalized.size() == 5 || normalized[5] == '!' ||
	                           normalized[5] == ':' || normalized[5] == ' ');
	const bool error = error_prefix || normalized.find("fatal error") != std::string::npos || leak ||
	                   normalized.find("must be used on a dynamic entity") != std::string::npos ||
	                   normalized.find("must be compiled with $staticprop") != std::string::npos ||
	                   normalized == "bad planenum" ||
	                   normalized.find("could not open instance file") != std::string::npos;
	const bool warning = normalized.find("warning:") != std::string::npos ||
	                     normalized.find("warning!") != std::string::npos ||
	                     normalized.find("couldn't") != std::string::npos ||
	                     normalized.find("could not") != std::string::npos ||
	                     normalized.find("can't find") != std::string::npos ||
	                     normalized.find("cannot find") != std::string::npos ||
	                     normalized.find("not found") != std::string::npos ||
	                     normalized.find("missing material") != std::string::npos ||
	                     normalized.find("missing model") != std::string::npos ||
	                     normalized.find("bad geometry on") != std::string::npos ||
	                     normalized.rfind("static prop ", 0) == 0 && normalized.find("outside the map") != std::string::npos;
	if (error || warning)
		stage.add_problem(error ? "error" : "warning", output_utf8(text));
}

struct Child
{
	Handle job, process, thread;
	~Child()
	{
		if (process.get())
		{
			// Covers timeouts, pipe/log exceptions, and descendants retaining pipe handles.
			TerminateJobObject(job.get(), ERROR_CANCELLED);
			WaitForSingleObject(process.get(), 5000);
		}
	}
};

struct AttributeList
{
	std::vector<unsigned char> storage;
	LPPROC_THREAD_ATTRIBUTE_LIST list = nullptr;
	~AttributeList()
	{
		if (list)
			DeleteProcThreadAttributeList(list);
	}
	void init(HANDLE *handles, size_t count)
	{
		SIZE_T size = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
		storage.resize(size);
		auto *attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
		if (!InitializeProcThreadAttributeList(attributes, 1, 0, &size))
			throw mcp::ToolError(win_error("Initializing compiler handle inheritance"));
		list = attributes;
		if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, count * sizeof(HANDLE), nullptr, nullptr))
			throw mcp::ToolError(win_error("Restricting compiler handle inheritance"));
	}
};

void append_output(Stage &stage, std::ofstream &log, const char *data, DWORD size)
{
	log.write(data, size);
	if (!log)
		throw mcp::ToolError("Cannot write the compile log. Check free disk space and file permissions.");
	stage.pending_output.append(data, size);
	size_t start = 0, end;
	while ((end = stage.pending_output.find_first_of("\r\n", start)) != std::string::npos)
	{
		parse_output_line(stage, stage.pending_output.substr(start, end - start));
		start = end + 1;
	}
	stage.pending_output.erase(0, start);
}

void run_stage(Stage &stage, std::ofstream &log, ULONGLONG deadline)
{
	const auto started = GetTickCount64();
	try
	{
		std::wstring command = quote(stage.exe.wstring());
		write_log(log, "\n=== " + stage.name + " ===\nExecutable: " + stage.exe.string() + "\n");
		for (const auto &arg : stage.args)
		{
			command += L' ';
			command += quote(wide(arg));
			write_log(log, "Argument: " + arg + "\n");
		}
		if (command.size() >= 32767)
			throw mcp::ToolError("Compiler command line exceeds Windows' 32767-character limit.");
		if (GetTickCount64() >= deadline)
		{
			stage.status = "timed_out";
			stage.reason = "The total compile timeout elapsed before this stage started.";
			throw mcp::ToolError("No compiler process was started.");
		}

		SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
		HANDLE read_handle = nullptr, write_handle = nullptr;
		if (!CreatePipe(&read_handle, &write_handle, &security, 0))
			throw mcp::ToolError(win_error("Creating compiler output pipe"));
		Handle pipe_read(read_handle), pipe_write(write_handle);
		if (!SetHandleInformation(pipe_read.get(), HANDLE_FLAG_INHERIT, 0))
			throw mcp::ToolError(win_error("Protecting compiler output pipe"));
		Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, 0, nullptr));
		if (input.get() == INVALID_HANDLE_VALUE)
			throw mcp::ToolError(win_error("Opening compiler standard input"));

		Child child;
		child.job.reset(CreateJobObjectW(nullptr, nullptr));
		if (!child.job.get())
			throw mcp::ToolError(win_error("Creating compiler process job"));
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
		limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		if (!SetInformationJobObject(child.job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
			throw mcp::ToolError(win_error("Configuring compiler process cleanup"));

		HANDLE inherited[] = {pipe_write.get(), input.get()};
		AttributeList attributes;
		attributes.init(inherited, 2);
		STARTUPINFOEXW startup{};
		startup.StartupInfo.cb = sizeof(startup);
		startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
		startup.StartupInfo.hStdOutput = pipe_write.get();
		startup.StartupInfo.hStdError = pipe_write.get();
		startup.StartupInfo.hStdInput = input.get();
		startup.lpAttributeList = attributes.list;
		PROCESS_INFORMATION process{};
		auto cwd = stage.exe.parent_path().wstring();
		if (!CreateProcessW(stage.exe.c_str(), command.data(), nullptr, nullptr, TRUE,
		                    CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT,
		                    nullptr, cwd.c_str(), &startup.StartupInfo, &process))
			throw mcp::ToolError(win_error("Starting compiler"));
		child.process.reset(process.hProcess);
		child.thread.reset(process.hThread);
		if (!AssignProcessToJobObject(child.job.get(), child.process.get()))
		{
			DWORD error = GetLastError();
			// A suspended, unassigned process is not covered by the job destructor.
			TerminateProcess(child.process.get(), ERROR_CANCELLED);
			throw mcp::ToolError(win_error("Assigning compiler process cleanup job", error));
		}
		if (ResumeThread(child.thread.get()) == static_cast<DWORD>(-1))
			throw mcp::ToolError(win_error("Resuming compiler"));
		child.thread.reset();
		pipe_write.reset();
		input.reset();

		std::array<char, 16384> buffer;
		bool finished = false, pipe_closed = false;
		ULONGLONG drain_deadline = 0;
		while (!pipe_closed || !finished)
		{
			// Limit each drain pass so a chatty process cannot starve timeout checks.
			for (int chunks = 0; !pipe_closed && chunks < 32; ++chunks)
			{
				DWORD available = 0;
				if (!PeekNamedPipe(pipe_read.get(), nullptr, 0, nullptr, &available, nullptr))
				{
					if (GetLastError() != ERROR_BROKEN_PIPE)
						throw mcp::ToolError(win_error("Inspecting compiler output pipe"));
					pipe_closed = true;
					break;
				}
				if (!available)
					break;
				DWORD received = 0;
				if (!ReadFile(pipe_read.get(), buffer.data(), std::min<DWORD>(available, static_cast<DWORD>(buffer.size())), &received, nullptr))
					throw mcp::ToolError(win_error("Reading compiler output"));
				append_output(stage, log, buffer.data(), received);
			}
			if (!finished)
			{
				auto now = GetTickCount64();
				DWORD wait = WaitForSingleObject(child.process.get(), now >= deadline ? 0 : static_cast<DWORD>(std::min<ULONGLONG>(50, deadline - now)));
				if (wait == WAIT_FAILED)
					throw mcp::ToolError(win_error("Waiting for compiler"));
				if (wait == WAIT_OBJECT_0)
				{
					DWORD code = 0;
					if (!GetExitCodeProcess(child.process.get(), &code))
						throw mcp::ToolError(win_error("Reading compiler exit status"));
					stage.exit_code = code;
					stage.status = code == 0 ? "succeeded" : "failed";
					finished = true;
					TerminateJobObject(child.job.get(), ERROR_CANCELLED);
					drain_deadline = GetTickCount64() + 2000;
				}
				else if (GetTickCount64() >= deadline)
				{
					stage.status = "timed_out";
					stage.reason = "The total compile timeout elapsed; the compiler process tree was terminated.";
					if (!TerminateJobObject(child.job.get(), ERROR_TIMEOUT))
						throw mcp::ToolError(win_error("Terminating timed-out compiler"));
					if (WaitForSingleObject(child.process.get(), 5000) != WAIT_OBJECT_0)
						throw mcp::ToolError("Timed-out compiler did not exit within the 5000 ms cleanup wait.");
					finished = true;
					drain_deadline = GetTickCount64() + 2000;
				}
			}
			else if (!pipe_closed)
			{
				if (GetTickCount64() >= drain_deadline)
					throw mcp::ToolError("Compiler output pipe did not close within the 2000 ms cleanup wait.");
				Sleep(1);
			}
		}
	}
	catch (const std::exception &error)
	{
		if (stage.status != "timed_out")
			stage.status = "failed";
		stage.error = error.what();
	}
	parse_output_line(stage, std::move(stage.pending_output));
	if (!stage.error.empty())
		stage.add_problem("error", stage.error);
	else if (stage.status == "failed")
	{
		std::string text = "Compiler exited with code " + stage.exit_code.dump() + ".";
		if (!stage.last_lines.empty())
			text += " Its last output:";
		for (const auto &line : stage.last_lines)
			text += "\n" + line;
		stage.add_problem("error", text);
	}
	else if (stage.status == "timed_out")
		stage.add_problem("error", stage.reason);
	stage.duration_ms = GetTickCount64() - started;
	write_log(log, "\n[" + stage.name + ": " + stage.status + "] " + stage.reason + stage.error + "\n");
	log.flush();
	if (!log)
		throw mcp::ToolError("Cannot flush the compile log. Check free disk space and file permissions.");
}

struct Snapshot
{
	fs::path map;
	hm::gamecfg::Config config;
	std::vector<std::string> messages;
};

mcp::Result compile_map(const mcp::json &args)
{
	const auto preset = mcp::args::str_or(args, "preset", "normal");
	if (preset != "fast" && preset != "normal" && preset != "final")
		throw mcp::ToolError("preset must be fast, normal or final.");
	const bool run_vis = mcp::args::boolean_or(args, "run_vis", true);
	const bool run_rad = mcp::args::boolean_or(args, "run_rad", true);
	const bool onlyents = mcp::args::boolean_or(args, "onlyents", false);
	const bool copy = mcp::args::boolean_or(args, "copy_to_game", false);
	const bool dry_run = mcp::args::boolean_or(args, "dry_run", false);
	const bool verbose = mcp::args::boolean_or(args, "verbose", false);
	const auto timeout = mcp::args::integer_or(args, "timeout_ms", kDefaultTimeout);
	if (timeout < 1000 || timeout > kDefaultTimeout)
		throw mcp::ToolError("timeout_ms must be between 1000 and 3600000 (one hour).");
	auto requested = mcp::args::str_or(args, "map", "");
	if (!requested.empty())
		requested = absolute_path(requested, "map").string();
	std::array<std::vector<std::string>, 3> extra = {
	    extra_args(args, "vbsp_args"), extra_args(args, "vvis_args"), extra_args(args, "vrad_args")};

	// No Hammer pointer escapes the UI callback; the potentially long pipeline is entirely Worker-side.
	auto snapshot = mainthread::call([&] {
		automation::Scope scope;
		auto *doc = hm::doc::require();
		auto path = requested.empty() ? hm::doc::path(doc) : requested;
		if (path.empty())
			throw mcp::ToolError("The map has no file path. Pass map to save it as a VMF, or use map_save first.");
		auto map = absolute_path(path, "map");
		if (lower(map.extension().string()) != ".vmf")
			throw mcp::ToolError("map_compile requires a .vmf document path.");
		if (!dry_run && !hm::doc::save(doc, requested))
			throw mcp::ToolError("Hammer could not save the map. Check the VMF path and write permissions.");
		if (!dry_run)
			map = absolute_path(hm::doc::path(doc), "saved map");
		return Snapshot{std::move(map), hm::gamecfg::get(doc), scope.messages()};
	});

	auto base = snapshot.map;
	base.replace_extension();
	auto bsp = base;
	bsp += ".bsp";
	auto lin = base;
	lin += ".lin";
	auto pts = base;
	pts += ".pts";
	auto pointfile = snapshot.config.map_format == 4 ? lin : pts;
	auto log_path = base;
	log_path += ".compile.log";
	Macros macros = {{"path", snapshot.map.parent_path().string()}, {"file", snapshot.map.stem().string()},
	                 {"ext", "vmf"}, {"gamedir", snapshot.config.game_dir}, {"bspdir", snapshot.config.bsp_dir},
	                 {"bsp_exe", snapshot.config.bsp}, {"vis_exe", snapshot.config.vis}, {"light_exe", snapshot.config.rad}};
	auto game_dir = absolute_path(expand(snapshot.config.game_dir, macros), "GameDir");
	require_directory(game_dir, "GameDir");
	macros["gamedir"] = game_dir.string();
	fs::path bsp_dir;
	if (copy)
	{
		bsp_dir = absolute_path(expand(snapshot.config.bsp_dir, macros), "BSPDir");
		prepare_bsp_directory(bsp_dir, game_dir, false);
		macros["bspdir"] = bsp_dir.string();
	}

	std::array<Stage, 4> stages;
	stages[0].name = "vbsp";
	stages[1].name = "vvis";
	stages[2].name = "vrad_restir";
	stages[3].name = "vrad_restir_sidecar";
	stages[1].enabled = run_vis;
	stages[2].enabled = stages[3].enabled = run_rad;
	const std::array<std::string, 3> executable = {snapshot.config.bsp, snapshot.config.vis, snapshot.config.rad};
	const std::array<const char *, 3> macro_names = {"bsp_exe", "vis_exe", "light_exe"};
	for (size_t i = 0; i < executable.size(); ++i)
	{
		auto &stage = stages[i];
		if (!stage.enabled)
		{
			stage.status = "disabled";
			stage.reason = "Disabled by run_" + std::string(i == 1 ? "vis" : "rad") + ".";
			continue;
		}
		stage.exe = absolute_path(expand(executable[i], macros), stage.name.c_str());
		if (i == 2)
			stage.exe.replace_filename("vrad_restir.exe");
		if (!regular_file(stage.exe))
			throw mcp::ToolError(stage.name + " executable does not exist: " + stage.exe.string() + ". Correct Hammer's game configuration.");
		macros[macro_names[i]] = stage.exe.string();
	}
	stages[3].exe = stages[2].exe;
	if (!run_rad)
	{
		stages[3].status = stages[2].status;
		stages[3].reason = stages[2].reason;
	}
	stages[0].args = {"-game", game_dir.string()};
	if (onlyents)
		stages[0].args.push_back("-onlyents");
	stages[1].args = {"-game", game_dir.string()};
	if (preset == "fast")
		stages[1].args.push_back("-fast");
	const auto light_dir = copy ? bsp_dir : bsp.parent_path();
	stages[2].args = {"-fast", "-game", game_dir.string()};
	stages[3].args = {"-restir_shadowmaps", preset == "fast" ? "-fast" : "-final",
	                  "-restir_skyibl", "-restir_maxbounces", "8", "-restir_hlight_density", "2",
	                  "-restir_lightdir", light_dir.string(), "-game", game_dir.string()};
	mcp::json notes = mcp::json::array();
	fs::path lights;
	if (run_rad)
	{
		for (size_t i = 0; i < extra[2].size(); ++i)
			if (lower(extra[2][i]) == "-lights" && i + 1 < extra[2].size())
			{
				lights = fs::path(expand(extra[2][i + 1], macros));
				if (lights.is_relative())
					lights = stages[2].exe.parent_path() / lights;
				stages[2].lights_found = stages[3].lights_found = true; // Explicit arguments remain the caller's choice.
			}
		if (lights.empty())
		{
			auto bin = stages[2].exe.parent_path();
			if (lower(bin.filename().string()) == "x64")
				bin = bin.parent_path();
			const std::array<fs::path, 4> candidates = {
			    game_dir / "lights.rad", game_dir.parent_path() / "hl2" / "lights.rad",
			    bin / "lights.rad", bin / "x64" / "lights.rad"};
			for (const auto &candidate : candidates)
				if (regular_file(candidate))
				{
					lights = candidate.lexically_normal();
					stages[2].lights_found = stages[3].lights_found = true;
					for (auto *stage : {&stages[2], &stages[3]})
						stage->args.insert(stage->args.end(), {"-lights", lights.string()});
					break;
				}
			if (lights.empty())
				notes.push_back("No lights.rad found in GameDir, ../hl2, bin or bin/x64; no automatic -lights argument was added. ReSTIR's missing-default-texlight message is informational.");
		}
	}
	for (size_t i = 0; i < extra.size(); ++i)
	{
		if (!stages[i].enabled)
			continue;
		for (size_t j = 0; j < extra[i].size(); ++j)
		{
			auto arg = expand(std::move(extra[i][j]), macros);
			if (i == 2)
			{
				// Do not let per-pass flags change the pipeline's input, mode or output.
				const auto option = lower(arg);
				if (option == "-ldr" || option == "-hdr" || option == "-both" || option == "-fast" || option == "-final" ||
				    option == "-restir_shadowmaps" || option == "-restir_lightdir" || option == "-restir_editor" || option == "-game")
					throw mcp::ToolError("map_compile sets lighting mode, preset and output paths itself; unsupported vrad_args option: " + arg);
				const bool sidecar_value = option == "-restir_runtime_cutoff" || option == "-restir_hlight_density" ||
				    option == "-restir_ambientgrid_reach" || option == "-restir_shadowmap_diagnostics" ||
				    option == "-restir_cubemap_materials" || option == "-restir_cubemap_exclude";
				if (sidecar_value || option == "-restir_preview" || option == "-restir_runtime_all")
				{
					stages[3].args.push_back(std::move(arg));
					if (sidecar_value)
					{
						if (++j == extra[i].size())
							throw mcp::ToolError("missing vrad_args value for " + option);
						stages[3].args.push_back(expand(std::move(extra[i][j]), macros));
					}
					continue;
				}
				stages[3].args.push_back(arg);
			}
			stages[i].args.push_back(std::move(arg));
		}
	}
	for (size_t i = 0; i < stages.size(); ++i)
		if (stages[i].enabled)
			stages[i].args.push_back(i == 0 ? snapshot.map.string() : base.string());

	bool bsp_before = regular_file(bsp), bsp_updated = false, leaked = false, pointfile_exists = false, copied = false;
	fs::file_time_type previous_write{};
	uintmax_t previous_size = 0;
	if (onlyents)
	{
		if (!bsp_before)
			throw mcp::ToolError("onlyents requires an existing BSP next to the VMF. Run a full compile first.");
		previous_write = fs::last_write_time(bsp);
		previous_size = fs::file_size(bsp);
	}
	std::string copy_status = copy ? "pending" : "disabled", copy_error;
	bool pipeline_ok = true;
	if (dry_run)
	{
		for (auto &stage : stages)
			if (stage.enabled)
				stage.status = "planned";
		if (copy)
			copy_status = "planned";
	}
	else
	{
		if (!regular_file(snapshot.map))
			throw mcp::ToolError("Hammer did not create the saved VMF: " + snapshot.map.string());
		std::ofstream log(log_path, std::ios::binary | std::ios::trunc);
		if (!log)
			throw mcp::ToolError("Cannot create compile log next to the VMF: " + log_path.string());
		write_log(log, "hammer_mcp map_compile\nMap: " + snapshot.map.string() + "\nConfiguration: " + snapshot.config.name + "\nPreset: " + preset + "\n");
		// Full vbsp builds must not turn an old BSP into apparent success; onlyents needs its BSP as input.
		if (!onlyents)
			remove_stale(bsp);
		remove_stale(lin);
		remove_stale(pts);
		const auto deadline = GetTickCount64() + static_cast<ULONGLONG>(timeout);
		std::string blocked_reason;
		for (auto &stage : stages)
		{
			if (!stage.enabled)
				continue;
			if (!pipeline_ok)
			{
				stage.status = "skipped";
				stage.reason = blocked_reason;
				write_log(log, "\n[" + stage.name + ": skipped] " + stage.reason + "\n");
				continue;
			}
			if (&stage == &stages[3] && copy)
				prepare_bsp_directory(bsp_dir, game_dir, true);
			run_stage(stage, log, deadline);
			if (stage.name == "vbsp")
			{
				const bool has_lin = regular_file(lin), has_pts = regular_file(pts);
				pointfile_exists = snapshot.config.map_format == 4 ? has_lin : has_pts;
				if (!pointfile_exists && (has_lin || has_pts))
				{
					pointfile = has_lin ? lin : pts;
					pointfile_exists = true;
				}
				leaked = stage.leaked || has_lin || has_pts;
				bool exists = regular_file(bsp);
				bsp_updated = exists && (!onlyents || fs::last_write_time(bsp) != previous_write || fs::file_size(bsp) != previous_size);
				if (leaked)
				{
					blocked_reason = "vbsp reported a leak; vis, rad and copying are not run.";
					stage.reason = blocked_reason;
					if (stage.status == "succeeded")
						stage.status = "leaked";
					write_log(log, "\n[vbsp leak] " + stage.reason + "\n");
					if (!stage.leaked)
						stage.add_problem("error", "Map leaked; a pointfile was generated.");
				}
				else if (stage.status == "succeeded" && !bsp_updated)
				{
					stage.status = "failed";
					stage.error = onlyents ? "vbsp did not update the existing BSP." : "vbsp did not produce a BSP.";
					stage.add_problem("error", stage.error);
					write_log(log, stage.error + "\n");
				}
			}
			if (stage.status != "succeeded" || leaked)
			{
				pipeline_ok = false;
				if (blocked_reason.empty())
					blocked_reason = stage.name + " " + stage.status + "; later stages are not run.";
			}
		}
		if (copy)
		{
			if (!pipeline_ok)
				copy_status = "skipped";
			else
			{
				prepare_bsp_directory(bsp_dir, game_dir, true);
				auto destination = bsp_dir / bsp.filename();
				std::error_code error;
				bool same = fs::equivalent(bsp, destination, error);
				if (same)
					copy_status = "already_in_game";
				else
				{
					error.clear();
					copied = fs::copy_file(bsp, destination, fs::copy_options::overwrite_existing, error);
					copy_status = copied ? "succeeded" : "failed";
					if (!copied)
					{
						copy_error = "Cannot copy BSP to " + destination.string() + ": " + error.message();
						pipeline_ok = false;
					}
				}
			}
		}
		write_log(log, "\nLeak: " + std::string(leaked ? "yes" : "no") + "\nBSP updated: " + (bsp_updated ? "yes" : "no") + "\nCopy: " + copy_status + "\n" + copy_error + "\n");
		log.flush();
		if (!log)
			throw mcp::ToolError("Cannot flush compile log: " + log_path.string());
	}

	mcp::json stage_results = mcp::json::array(), problems = mcp::json::array();
	for (const auto &stage : stages)
	{
		stage_results.push_back(stage.json(verbose));
		for (const auto &problem : stage.problems)
			problems.push_back(problem);
		for (const auto &note : stage.notes)
			if (std::find(notes.begin(), notes.end(), mcp::json(note)) == notes.end())
				notes.push_back(note);
	}
	if (!copy_error.empty())
		problems.push_back({{"stage", "copy"}, {"severity", "error"}, {"text", copy_error}});
	mcp::json result = {{"status", dry_run ? "planned" : pipeline_ok ? "succeeded" : leaked ? "leaked" : "failed"},
	                    {"map", snapshot.map.string()}, {"dry_run", dry_run}, {"success", !dry_run && pipeline_ok},
	                    {"stages", std::move(stage_results)}, {"problems", std::move(problems)}, {"notes", std::move(notes)},
	                    {"bsp", bsp.string()}, {"bsp_exists", regular_file(bsp)}, {"bsp_updated", bsp_updated},
	                    {"leaked", leaked}, {"pointfile", pointfile_exists ? mcp::json(pointfile.string()) : mcp::json(nullptr)},
	                    {"log", log_path.string()}, {"copy_status", copy_status},
	                    {"game_bsp", copy ? mcp::json((bsp_dir / bsp.filename()).string()) : mcp::json(nullptr)},
	                    {"lights_file", lights.empty() ? mcp::json(nullptr) : mcp::json(lights.string())}};
	if (verbose)
	{
		result["preset"] = preset;
		result["configuration"] = snapshot.config.name;
		result["game_dir"] = game_dir.string();
		result["timeout_ms"] = timeout;
	}
	if (!snapshot.messages.empty())
		result["hammer_messages"] = snapshot.messages;
	return mcp::Result().json(result);
}

void register_build_tools()
{
	mcp::Tool tool;
	tool.name = "map_compile";
	tool.description = "Save/compile VMF with configured vbsp/vvis and two vrad_restir passes (HDR BSP lighting, then .light); waits, stops on failure/leak; no game launch. Full builds clear stale BSP/pointfiles. Defaults:run_vis/run_rad=true,other flags=false,preset=normal,timeout_ms=3600000.";
	tool.thread = mcp::Thread::Worker;
	tool.destructive = true;
	tool.timeout_ms = kDefaultTimeout + 15000;
	tool.input_schema = mcp::schema::object({
	    {"map", mcp::schema::string("Save-as .vmf; required if unsaved,else current")},
	    {"preset", mcp::schema::enumeration({"fast", "normal", "final"}, "fast: vvis and .light -fast; normal/final: .light -final. BSP lighting always -fast")},
	    {"vbsp_args", mcp::schema::array(mcp::schema::string(""), "All *_args: unquoted extra argv before input; macros:$path,$file,$ext=vmf,$gamedir,$bspdir,$bsp_exe,$vis_exe,$light_exe,${name},%ENV%")},
	    {"vvis_args", mcp::schema::array(mcp::schema::string(""), "")},
	    {"vrad_args", mcp::schema::array(mcp::schema::string(""), "Extra ReSTIR arguments; shadowmap-only options go to the .light pass. -lights overrides lights.rad search:GameDir,../hl2,compiler bin,bin/x64")},
	    {"run_vis", mcp::schema::boolean("false still permits ReSTIR")},
	    {"run_rad", mcp::schema::boolean("Both ReSTIR passes; .light writes to BSPDir when copy_to_game, otherwise beside the VMF")},
	    {"onlyents", mcp::schema::boolean("Existing BSP required/preserved and updated; vis/rad independent")},
	    {"copy_to_game", mcp::schema::boolean("Overwrite BSPDir from fresh BSP; mkdir only under junction-resolved GameDir")},
	    {"dry_run", mcp::schema::boolean("Plan only; no writes/processes")},
	    {"verbose", mcp::schema::boolean("Plans,not log")},
	    {"timeout_ms", mcp::schema::integer("1000..3600000 ms total; kills process tree; cleanup may add 15s")},
	});
	tool.handler = compile_map;
	mcp::register_tool(std::move(tool));
}
} // namespace

HMCP_REGISTER_TOOLS(register_build_tools)
