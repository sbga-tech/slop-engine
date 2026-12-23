#pragma once
// Connects the MCP server to Hammer's startup, main loop and shutdown (see CHammer).
//
// Command line:
//   -nomcp           no server
//   -mcp_owned       started by hammer_mcp.exe: exit when the last client disconnects
//   -mcp_headless    nobody can see the windows: never wait for a dialog
//   -mcp_log <file>  server log
#include <string>

class CEditGameConfigs;

namespace host
{
void start();             // options are loaded, no game configuration chosen yet
void main_loop_started(); // Hammer is initialised
void stop();              // the main loop has ended

// Lets a client answer the startup dialog with game_config_select while it is open. When nobody can see
// the dialog, the first configuration is chosen after ten seconds.
class GameConfigPrompt
{
public:
	explicit GameConfigPrompt(CEditGameConfigs &dialog);
	~GameConfigPrompt();
	GameConfigPrompt(const GameConfigPrompt &) = delete;
	GameConfigPrompt &operator=(const GameConfigPrompt &) = delete;
};

bool owned();
bool headless();

// True while Hammer's main loop is running.
bool ready();
// Blocks the calling (non-UI) thread until ready() or timeout. Returns ready().
bool wait_ready(unsigned timeout_ms);

// Directory of hammer.exe, UTF-8.
std::string hammer_bin();
// Hammer's CMainFrame HWND (nullptr before ready).
void *main_hwnd();

// One iteration of Hammer's main loop body (RunFrame + message pump + idle). UI thread only.
void pump_once();

// Asks Hammer to exit, or ends the process when it is still starting.
void request_exit();

// Publishes the open maps for hammer_mcp.exe --attach / --map. UI thread; also runs on a timer.
void refresh_instance();

// Serializes map-path claims between Hammer instances and rejects a path already open elsewhere (UTF-8).
class MapPathGuard
{
public:
	explicit MapPathGuard(const std::string &path);
	~MapPathGuard();
	MapPathGuard(const MapPathGuard &) = delete;
	MapPathGuard &operator=(const MapPathGuard &) = delete;
private:
	void *mutex_ = nullptr;
};
} // namespace host
