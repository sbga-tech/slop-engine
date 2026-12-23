#include "mcp/prelude.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <format>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

#include "mcp/server.h"
#include "mcp/game_config.h"
#include "mcp/automation.h"
#include "mcp/host.h"
#include "mcp/log.h"
#include "mcp/main_thread.h"
#include "mcp/tools.h"

namespace mcp
{
namespace
{
constexpr const char *kServerName = "hammer-mcp";
constexpr const char *kServerVersion = "1.0.0";
constexpr const char *kDefaultProtocol = "2025-06-18";
constexpr unsigned kReadyTimeoutMs = 300000;

constexpr const char *kInstructions =
    "Live control of the Hammer map editor (Left 4 Dead 2, x64) this server is part of.\n"
    "Conventions: Hammer units, Z is up; 2D views are 'top' (X/Y), 'front' (Y/Z) and 'side' (X/Z). "
    "Every map object (solid, entity, group) has a stable integer id; faces are addressed as "
    "{solid id, face index} or by face id. Most edit tools accept explicit ids; when ids are omitted they act on "
    "the current selection. All edits go through Hammer's undo history (use 'undo'/'redo'). "
    "Start with 'game_config_list', which is available even before Hammer is ready. If pending_selection is true, "
    "use 'game_config_select' to finish the startup dialog. Otherwise use 'hammer_status'; open or create a map "
    "with 'map_open'/'map_new'; use 'view_capture' to look at the result. Headless runs default to the first game "
    "configuration; launch with --game to choose another. Dialogs raised during ordinary tool calls are intercepted "
    "and reported in the 'Hammer messages' block of the result.";

struct Session
{
	HANDLE pipe = nullptr;
	HANDLE cancel = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	std::mutex out_mutex;
	std::condition_variable out_cv;
	std::deque<std::string> output;
	std::thread reader, writer;
	std::atomic<bool> connected{true};
	std::atomic<bool> reader_done{false}, writer_done{false};
	bool output_stopped = false;
	bool attached = false;

	void close()
	{
		if (pipe) CloseHandle(pipe);
		if (cancel) CloseHandle(cancel);
		pipe = cancel = nullptr;
	}
	~Session() { close(); }
};

struct Request
{
	std::shared_ptr<Session> session;
	json message;
	bool disconnected = false;
};

std::mutex g_serverMutex;
// Never destroyed: when Hammer fails to start, the process ends with these threads still running.
std::thread &g_listener = *new std::thread, &g_worker = *new std::thread;
HANDLE g_stopEvent = nullptr, g_sessionsChanged = nullptr;
std::mutex g_qMutex;
std::condition_variable g_qCv;
std::deque<Request> g_queue;
std::vector<std::shared_ptr<Session>> g_sessions;
std::atomic<bool> g_stop{true}, g_exitRequested{false}, g_currentAttached{false};
std::atomic<unsigned> g_liveSessions{0};
bool g_started = false;
bool g_hadSession = false; // listener thread only

void disconnect(const std::shared_ptr<Session> &session)
{
	{
		std::lock_guard lock(g_qMutex);
		if (!session->connected.exchange(false)) return;
		--g_liveSessions;
		if (!g_stop)
			g_queue.push_back({session, {}, true});
	}
	SetEvent(session->cancel);
	{
		std::lock_guard lock(session->out_mutex);
		session->output_stopped = true;
		session->output.clear();
	}
	session->out_cv.notify_one();
	SetEvent(g_sessionsChanged);
	g_qCv.notify_one();
}

void send(const std::shared_ptr<Session> &session, const json &msg)
{
	if (!session->connected || g_stop) return;
	std::string line = msg.dump(-1, ' ', false, json::error_handler_t::replace);
	line += '\n';
	{
		std::lock_guard lock(session->out_mutex);
		if (session->output_stopped || !session->connected || g_stop) return;
		session->output.push_back(std::move(line));
	}
	session->out_cv.notify_one();
}

void reply(const std::shared_ptr<Session> &session, const json &id, json result)
{
	send(session, {{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(result)}});
}

void reply_error(const std::shared_ptr<Session> &session, const json &id, int code, const std::string &message)
{
	send(session, {{"jsonrpc", "2.0"}, {"id", id}, {"error", {{"code", code}, {"message", message}}}});
}

json tools_list()
{
	json arr = json::array();
	for (const auto &t : tools())
	{
		json annotations = {{"readOnlyHint", t.read_only}, {"destructiveHint", t.destructive}};
		arr.push_back({{"name", t.name}, {"description", t.description}, {"inputSchema", t.input_schema}, {"annotations", annotations}});
	}
	return {{"tools", arr}};
}

Result run_tool(const Tool &tool, const json &arguments, std::vector<std::string> &messages)
{
	if (g_stop) throw ToolError("Hammer is shutting down.");
	if (tool.thread == Thread::Worker && !mainthread::is_main())
	{
		if (tool.requires_doc && !mainthread::call([] {
			    if (g_stop) throw ToolError("Hammer is shutting down.");
			    return doc_available();
		    }))
			throw ToolError("No map document is open. Use map_new or map_open first.");
		if (g_stop) throw ToolError("Hammer is shutting down.");
		return tool.handler(arguments);
	}
	return mainthread::call(
	    [&]() -> Result {
		    if (g_stop) throw ToolError("Hammer is shutting down.");
		    automation::Scope scope;
		    Result r;
		    try
		    {
			    if (tool.requires_doc && !doc_available())
				    throw ToolError("No map document is open. Use map_new or map_open first.");
			    r = tool.handler(arguments);
		    }
		    catch (...)
		    {
			    messages = scope.messages();
			    throw;
		    }
		    messages = scope.messages();
		    return r;
	    },
	    tool.timeout_ms);
}

bool wait_for_hammer()
{
	const auto deadline = GetTickCount64() + kReadyTimeoutMs;
	while (!host::ready())
	{
		// A startup chooser is serviced by this same worker queue. Do not let a normal
		// tool's ready wait prevent game_config_select from ever reaching that queue.
		if (g_stop || hm::gameconfig::pending() || GetTickCount64() >= deadline)
			return false;
		host::wait_ready(100);
	}
	return !g_stop;
}

void append_messages(Result &result, const std::vector<std::string> &messages)
{
	std::vector<std::string> lines;
	std::unordered_set<std::string> seen;
	for (auto message = messages.rbegin(); message != messages.rend(); ++message)
	{
		size_t end = message->size();
		while (end)
		{
			const size_t newline = message->rfind('\n', end - 1);
			const size_t start = newline == std::string::npos ? 0 : newline + 1;
			std::string line = message->substr(start, end - start);
			if (!line.empty() && line.back() == '\r') line.pop_back();
			if (!line.empty() && seen.insert(line).second && lines.size() < 10) lines.push_back(std::move(line));
			if (newline == std::string::npos) break;
			end = newline;
		}
	}
	if (lines.empty()) return;
	std::string block = "Hammer messages:";
	if (seen.size() > lines.size()) block += std::format("\n... {} more", seen.size() - lines.size());
	for (auto it = lines.rbegin(); it != lines.rend(); ++it) block += "\n" + *it;
	result.text(std::move(block));
}

Result invoke_tool(const Tool &tool, const json &arguments, bool validated = false)
{
	if (!validated)
		if (auto error = argument_error(tool, arguments); !error.is_null())
			return Result().json(error).error();
	Result result;
	std::vector<std::string> messages;
	try
	{
		result = run_tool(tool, arguments, messages);
	}
	catch (const ToolError &e) { result = Result().text(e.what()).error(); }
	catch (const mainthread::SehError &e)
	{
		hlog::error("tool {} crashed inside Hammer: {}", tool.name, e.what());
		result = Result().text(std::format("Internal error inside Hammer while running {}: {}", tool.name, e.what())).error();
	}
	catch (const std::exception &e)
	{
		hlog::error("tool {} failed: {}", tool.name, e.what());
		result = Result().text(std::format("{} failed: {}", tool.name, e.what())).error();
	}
	catch (...) { result = Result().text(std::format("{} failed with an unknown exception", tool.name)).error(); }
	// Each batch item already carries its own bounded messages.
	if (tool.name != "batch") append_messages(result, messages);
	if (result.content().empty()) result.text("ok");
	return result;
}

void register_batch()
{
	Tool tool;
	tool.name = "batch";
	tool.description = "Run calls in order on Hammer's UI thread in one request. Each call is schema-validated before dispatch; nested batch is forbidden. stop_on_error defaults true; completed edits are not rolled back. Native tools retain per-call undo steps: undo_name is a descriptive label only, not an undo group.";
	auto call = schema::object({
	    {"tool", schema::string("Registered tool name; batch cannot call itself.")},
	    {"arguments", {{"type", "object"}, {"description", "Tool arguments; validated against that tool's inputSchema. Omitted means an empty object."}}},
	}, {"tool"});
	tool.input_schema = schema::object({
	    {"calls", schema::array(std::move(call), "Calls to run in order; each entry contains tool and optional arguments.")},
	    {"stop_on_error", schema::boolean("Stop after the first failed call; default true. Already completed edits remain.")},
	    {"undo_name", schema::string("Optional descriptive label. Hammer retains each tool's own undo step; does not group edits.")},
	}, {"calls"});
	tool.input_schema["properties"]["calls"]["minItems"] = 1;
	tool.requires_doc = false;
	tool.timeout_ms = 300000;
	tool.handler = [](const json &arguments) {
		json results = json::array();
		size_t failures = 0;
		for (const auto &call : arguments["calls"])
		{
			const auto name = call["tool"].get<std::string>();
			const Tool *inner = find_tool(name);
			Result result;
			if (name == "batch") result = Result().text("Nested batch calls are forbidden.").error();
			else if (!inner) result = Result().text("Unknown tool: " + name).error();
			else result = invoke_tool(*inner, call.value("arguments", json::object()));
			json item = {{"tool", name}};
			json content = json::array();
			for (const auto &entry : result.content())
			{
				if (entry.value("type", "") == "text")
				{
					json parsed = json::parse(entry["text"].get_ref<const std::string &>(), nullptr, false);
					content.push_back(parsed.is_discarded() ? entry["text"] : std::move(parsed));
				}
				else content.push_back(entry);
			}
			item[result.is_error() ? "error" : "result"] = content.empty() ? json("ok") : std::move(content[0]);
			if (content.size() > 1)
			{
				content.erase(content.begin());
				item["content"] = std::move(content);
			}
			results.push_back(std::move(item));
			if (result.is_error())
			{
				++failures;
				if (args::boolean_or(arguments, "stop_on_error", true)) break;
			}
		}
		json out = {{"results", std::move(results)}, {"errors", failures}, {"undo_mode", "per_call"}};
		out["stopped"] = out["results"].size() < arguments["calls"].size();
		if (arguments.contains("undo_name")) out["undo_name"] = arguments["undo_name"];
		return Result().json(out).error(failures != 0);
	};
	register_tool(std::move(tool));
}

void handle_tools_call(const std::shared_ptr<Session> &session, const json &id, const json &params)
{
	if (!params.is_object() || !params.contains("name") || !params["name"].is_string())
	{
		reply_error(session, id, -32602, "tools/call requires a string name and object arguments.");
		return;
	}
	const auto name = params["name"].get<std::string>();
	const Tool *tool = find_tool(name);
	if (!tool) { reply_error(session, id, -32602, "Unknown tool: " + name); return; }
	const json &arguments = params.contains("arguments") ? params["arguments"] : json::object();
	Result result;
	if (auto error = argument_error(*tool, arguments); !error.is_null())
		result = Result().json(error).error();
	else if (!tool->available_before_ready && !wait_for_hammer())
		result = Result().text(hm::gameconfig::pending()
		                          ? "Hammer is waiting for a startup game configuration; call game_config_list, then game_config_select."
		                          : "Hammer is still starting up (or failed to start). Try again shortly.").error();
	else
		result = invoke_tool(*tool, arguments, true);
	reply(session, id, {{"content", result.content()}, {"isError", result.is_error()}});
}

void handle_message(const std::shared_ptr<Session> &session, const json &msg)
{
	if (!msg.is_object())
		return;
	bool isRequest = msg.contains("id") && !msg["id"].is_null();
	json id = isRequest ? msg["id"] : json();
	std::string method = msg.value("method", "");
	json params = msg.contains("params") ? msg["params"] : json::object();

	if (method.empty())
		return; // a response to something we never send requests for

	if (method == "initialize")
	{
		std::string requested = params.value("protocolVersion", kDefaultProtocol);
		static const char *supported[] = {"2025-06-18", "2025-03-26", "2024-11-05"};
		std::string version = kDefaultProtocol;
		for (auto *v : supported)
			if (requested == v)
				version = v;
		reply(session, id, {{"protocolVersion", version},
		                   {"capabilities", {{"tools", {{"listChanged", false}}}}},
		                   {"serverInfo", {{"name", kServerName}, {"version", kServerVersion}}},
		                   {"instructions", kInstructions}});
		return;
	}
	if (method == "ping")
	{
		if (isRequest)
			reply(session, id, json::object());
		return;
	}
	if (method == "tools/list")
	{
		reply(session, id, tools_list());
		return;
	}
	if (method == "tools/call")
	{
		handle_tools_call(session, id, params);
		return;
	}
	if (method.rfind("notifications/", 0) == 0)
		return;
	if (isRequest)
		reply_error(session, id, -32601, std::format("Method not found: {}", method));
}

void dispatch(const std::shared_ptr<Session> &session, const json &msg)
{
	try
	{
		handle_message(session, msg);
	}
	catch (const std::exception &e)
	{
		hlog::error("MCP dispatch error: {}", e.what());
		if (msg.is_object() && msg.contains("id"))
			reply_error(session, msg["id"], -32603, e.what());
	}
}

void worker_main()
{
	for (;;)
	{
		Request request;
		bool exit = false;
		{
			std::unique_lock lock(g_qMutex);
			g_qCv.wait(lock, [] { return g_stop || !g_queue.empty(); });
			if (g_stop) return;
			request = std::move(g_queue.front());
			g_queue.pop_front();
			if (request.disconnected && host::owned() && g_liveSessions == 0 && g_queue.empty())
			{
				// Commit under the same lock used to accept sessions and enqueue calls.
				// Earlier EOFs cannot skip another session's already queued work.
				g_exitRequested = true;
				exit = true;
			}
		}
		if (exit)
		{
			hlog::info("Last MCP client disconnected; shutting Hammer down");
			SetEvent(g_stopEvent);
			host::request_exit();
			return;
		}
		if (request.disconnected) continue;
		// One worker serializes tools; this flag also remains visible on the UI thread.
		struct AttachedScope
		{
			explicit AttachedScope(bool attached) { g_currentAttached = attached; }
			~AttachedScope() { g_currentAttached = false; }
		} scope(request.session->attached);
		dispatch(request.session, request.message);
	}
}

void enqueue(const std::shared_ptr<Session> &session, json msg)
{
	if (!session->connected || g_stop || g_exitRequested) return;
	// Cheap requests never wait behind a tool or a client blocked reading its output.
	const auto method = msg.is_object() ? msg.find("method") : msg.end();
	if (method != msg.end() && method->is_string())
	{
		const auto &name = method->get_ref<const std::string &>();
		if (name == "ping" || name == "initialize" || name == "tools/list" || name.rfind("notifications/", 0) == 0)
		{
			dispatch(session, msg);
			return;
		}
	}
	{
		std::lock_guard lock(g_qMutex);
		if (!session->connected || g_stop || g_exitRequested) return;
		g_queue.push_back({session, std::move(msg), false});
	}
	g_qCv.notify_one();
}

void process_line(const std::shared_ptr<Session> &session, std::string_view line)
{
	while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
		line.remove_suffix(1);
	if (line.empty()) return;
	json msg;
	try
	{
		msg = json::parse(line);
	}
	catch (const std::exception &e)
	{
		hlog::warn("invalid JSON from client: {}", e.what());
		send(session, {{"jsonrpc", "2.0"}, {"id", nullptr}, {"error", {{"code", -32700}, {"message", "Parse error"}}}});
		return;
	}
	if (msg.is_array())
	{
		for (auto &m : msg) enqueue(session, std::move(m));
	}
	else
		enqueue(session, std::move(msg));
}

// Overlapped, so that cancellation cannot race entry into Read/WriteFile.
bool transfer(Session &session, HANDLE event, bool writing, char *data, DWORD size, DWORD &transferred)
{
	if (!session.connected || g_stop) return false;
	OVERLAPPED overlapped = {};
	overlapped.hEvent = event;
	ResetEvent(event);
	BOOL ok = writing ? WriteFile(session.pipe, data, size, &transferred, &overlapped)
	                  : ReadFile(session.pipe, data, size, &transferred, &overlapped);
	if (!ok && GetLastError() == ERROR_IO_PENDING)
	{
		HANDLE waits[] = {event, session.cancel};
		if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) != WAIT_OBJECT_0)
			CancelIoEx(session.pipe, &overlapped);
		// Never destroy OVERLAPPED storage until the cancelled operation has completed.
		ok = GetOverlappedResult(session.pipe, &overlapped, &transferred, TRUE);
	}
	return ok && transferred != 0;
}

void reader_main(const std::shared_ptr<Session> &session)
{
	HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	try
	{
		if (!event)
			throw std::runtime_error("Cannot create MCP pipe read event");
		std::string buffer;
		char chunk[65536];
		while (session->connected && !g_stop)
		{
			DWORD got = 0;
			if (!transfer(*session, event, false, chunk, sizeof(chunk), got)) break;
			buffer.append(chunk, got);
			size_t start = 0, pos;
			while ((pos = buffer.find('\n', start)) != std::string::npos)
			{
				process_line(session, std::string_view(buffer.data() + start, pos - start));
				start = pos + 1;
			}
			buffer.erase(0, start);
		}
		if (!buffer.empty() && session->connected && !g_stop)
			process_line(session, buffer);
	}
	catch (const std::exception &e) { hlog::error("MCP reader failed: {}", e.what()); }
	if (event) CloseHandle(event);
	disconnect(session);
	session->reader_done = true;
	SetEvent(g_sessionsChanged);
}

void writer_main(const std::shared_ptr<Session> &session)
{
	HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	try
	{
		if (!event)
			throw std::runtime_error("Cannot create MCP pipe write event");
		for (;;)
		{
			std::string line;
			{
				std::unique_lock lock(session->out_mutex);
				session->out_cv.wait(lock, [&] { return session->output_stopped || !session->output.empty(); });
				if (session->output_stopped) break;
				line = std::move(session->output.front());
				session->output.pop_front();
			}
			size_t offset = 0;
			while (offset < line.size())
			{
				DWORD written = 0;
				const auto size = static_cast<DWORD>(std::min<size_t>(line.size() - offset, MAXDWORD));
				if (!transfer(*session, event, true, line.data() + offset, size, written))
				{
					disconnect(session);
					break;
				}
				offset += written;
			}
		}
	}
	catch (const std::exception &e) { hlog::error("MCP writer failed: {}", e.what()); }
	if (event) CloseHandle(event);
	disconnect(session);
	session->writer_done = true;
	SetEvent(g_sessionsChanged);
}

void add_session(const std::shared_ptr<Session> &session)
{
	bool failed = false;
	{
		std::lock_guard lock(g_qMutex);
		if (g_stop || g_exitRequested) return;
		g_sessions.push_back(session);
		++g_liveSessions;
		try
		{
			session->writer = std::thread(writer_main, session);
			session->reader = std::thread(reader_main, session);
		}
		catch (const std::exception &e)
		{
			hlog::error("Cannot start MCP session: {}", e.what());
			session->reader_done = !session->reader.joinable();
			session->writer_done = !session->writer.joinable();
			failed = true;
		}
	}
	if (failed) disconnect(session);
	SetEvent(g_sessionsChanged);
}

void cancel_session(Session &session)
{
	SetEvent(session.cancel);
	{
		std::lock_guard lock(session.out_mutex);
		session.output_stopped = true;
		session.output.clear();
	}
	session.out_cv.notify_one();
}

bool reap_sessions(bool stopping)
{
	std::lock_guard lock(g_qMutex);
	bool pending = false;
	for (auto it = g_sessions.begin(); it != g_sessions.end();)
	{
		auto &session = **it;
		if (stopping && session.connected.exchange(false)) --g_liveSessions;
		if (stopping || !session.connected)
		{
			cancel_session(session);
			pending = true;
		}
		if (!session.reader_done || !session.writer_done)
		{
			++it;
			continue;
		}
		// Done flags are published after the last session access in each I/O thread.
		// Only this listener owns their joins and the underlying handle closure.
		if (session.reader.joinable()) session.reader.join();
		if (session.writer.joinable()) session.writer.join();
		session.close();
		it = g_sessions.erase(it);
	}
	return stopping ? !g_sessions.empty() : pending;
}

HANDLE create_pipe()
{
	return CreateNamedPipeW(pipe_name().c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
	                        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
	                        PIPE_UNLIMITED_INSTANCES, 65536, 65536, 0, nullptr);
}

void listener_main(HANDLE pipe, HANDLE event)
{
	OVERLAPPED connect = {};
	connect.hEvent = event;
	bool waiting = false;
	while (!g_stop && !g_exitRequested)
	{
		const bool cancelling = reap_sessions(false);
		if (pipe == INVALID_HANDLE_VALUE)
		{
			pipe = create_pipe();
			if (pipe == INVALID_HANDLE_VALUE)
			{
				hlog::error("Cannot create MCP pipe instance ({})", GetLastError());
				WaitForSingleObject(g_stopEvent, 20);
				continue;
			}
		}
		if (!waiting)
		{
			ResetEvent(event);
			const BOOL connected = ConnectNamedPipe(pipe, &connect);
			const DWORD error = connected ? ERROR_SUCCESS : GetLastError();
			if (connected || error == ERROR_PIPE_CONNECTED)
			{
				auto session = std::make_shared<Session>();
				session->pipe = pipe;
				session->attached = !host::owned() || g_hadSession;
				g_hadSession = true;
				pipe = INVALID_HANDLE_VALUE;
				if (session->cancel) add_session(session);
				continue;
			}
			if (error != ERROR_IO_PENDING)
			{
				CloseHandle(pipe);
				pipe = INVALID_HANDLE_VALUE;
				continue;
			}
			waiting = true;
		}
		HANDLE waits[] = {g_stopEvent, g_sessionsChanged, event};
		const DWORD result = WaitForMultipleObjects(3, waits, FALSE, cancelling ? 20 : INFINITE);
		if (result == WAIT_OBJECT_0 + 2)
		{
			DWORD ignored = 0;
			if (GetOverlappedResult(pipe, &connect, &ignored, FALSE))
			{
				auto session = std::make_shared<Session>();
				session->pipe = pipe;
				session->attached = !host::owned() || g_hadSession;
				g_hadSession = true;
				pipe = INVALID_HANDLE_VALUE;
				if (session->cancel) add_session(session);
			}
			else
			{
				CloseHandle(pipe);
				pipe = INVALID_HANDLE_VALUE;
			}
			waiting = false;
		}
	}
	if (pipe != INVALID_HANDLE_VALUE)
	{
		if (waiting)
		{
			CancelIoEx(pipe, &connect);
			DWORD ignored = 0;
			GetOverlappedResult(pipe, &connect, &ignored, TRUE);
		}
		CloseHandle(pipe);
	}
	CloseHandle(event);
	while (reap_sessions(true))
		WaitForSingleObject(g_sessionsChanged, 20);
}
} // namespace

void start_server()
{
	std::unique_lock lock(g_serverMutex);
	if (g_started) throw std::runtime_error("MCP server is already running");
	register_batch();
	check_tool_schemas();
	g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	g_sessionsChanged = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	HANDLE pipe = create_pipe();
	if (!g_stopEvent || !g_sessionsChanged || !event || pipe == INVALID_HANDLE_VALUE)
	{
		const DWORD error = GetLastError();
		if (g_stopEvent) CloseHandle(g_stopEvent);
		if (g_sessionsChanged) CloseHandle(g_sessionsChanged);
		if (event) CloseHandle(event);
		if (pipe != INVALID_HANDLE_VALUE) CloseHandle(pipe);
		g_stopEvent = g_sessionsChanged = nullptr;
		throw std::runtime_error(std::format("Cannot start MCP listener ({})", error));
	}
	g_stop = false;
	g_exitRequested = false;
	g_started = true;
	try
	{
		g_worker = std::thread(worker_main);
		g_listener = std::thread(listener_main, pipe, event);
	}
	catch (...)
	{
		if (!g_listener.joinable())
		{
			CloseHandle(pipe);
			CloseHandle(event);
		}
		lock.unlock();
		stop_server();
		throw;
	}
	// A byte-mode pipe instance already exists before the registry advertises it.
}

void stop_server()
{
	std::lock_guard serverLock(g_serverMutex);
	if (!g_started) return;
	{
		std::lock_guard lock(g_qMutex);
		g_stop = true;
		g_queue.clear();
	}
	SetEvent(g_stopEvent);
	SetEvent(g_sessionsChanged);
	g_qCv.notify_all();
	// Cancel and close every transport first, so clients see EOF even if a tool is
	// still unwinding. The listener is the sole joiner of all session I/O threads.
	if (g_listener.joinable()) g_listener.join();
	if (g_worker.joinable())
	{
		while (WaitForSingleObject(g_worker.native_handle(), 10) == WAIT_TIMEOUT)
		{
			// No RunFrame/idle work after MainLoop has returned. Pending server jobs
			// observe g_stop before touching Hammer, and release the waiting worker.
			if (mainthread::is_main()) mainthread::drain_pending();
		}
		g_worker.join();
	}
	CloseHandle(g_stopEvent);
	CloseHandle(g_sessionsChanged);
	g_stopEvent = g_sessionsChanged = nullptr;
	g_currentAttached = false;
	g_started = false;
}

unsigned shared_sessions() { return g_liveSessions.load(); }
bool attached_session() { return g_currentAttached.load(); }
std::wstring pipe_name() { return L"\\\\.\\pipe\\hammer_mcp." + std::to_wstring(GetCurrentProcessId()); }

void notify(const char *method, const char *paramsJson)
{
	json msg = {{"jsonrpc", "2.0"}, {"method", method}};
	if (paramsJson) msg["params"] = json::parse(paramsJson);
	std::vector<std::shared_ptr<Session>> sessions;
	{
		std::lock_guard lock(g_qMutex);
		sessions = g_sessions;
	}
	for (const auto &session : sessions) send(session, msg);
}
} // namespace mcp
