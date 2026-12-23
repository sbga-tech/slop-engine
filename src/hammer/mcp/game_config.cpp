#include "mcp/prelude.h"

#include <atomic>
#include <mutex>
#include <stdexcept>

#include "editgameconfigs.h"
#include "gameconfig.h"
#include "options.h"

#include "mcp/core.h"
#include "mcp/game_config.h"
#include "mcp/host.h"
#include "mcp/instances.h"
#include "mcp/log.h"
#include "mcp/main_thread.h"

namespace hm::gameconfig
{
namespace
{
std::mutex g_mutex;
std::vector<Config> g_configs;
std::optional<Config> g_active;
std::atomic<bool> g_pending{false};
CEditGameConfigs *g_dialog = nullptr; // UI thread only
UINT_PTR g_fallback = 0;              // UI thread only

template <class Match> Config find(Match match, const std::string &error)
{
	std::lock_guard lock(g_mutex);
	for (const auto &config : g_configs)
		if (match(config)) return config;
	throw std::runtime_error(error + " Use game_config_list to see the available configurations.");
}

std::wstring normalize_dir(const std::string &path) { return sharing::normalize(sharing::wide(path)); }

void CALLBACK fallback(HWND, UINT, UINT_PTR, DWORD)
{
	hlog::info("nobody selected a game configuration; using '{}'", Options.configs.GetGameConfig(0)->szName);
	g_dialog->Choose(Options.configs.GetGameConfig(0));
}
} // namespace

void initialize()
{
	std::lock_guard lock(g_mutex);
	g_configs.clear();
	for (int i = 0; i < Options.configs.GetGameConfigCount(); ++i)
	{
		CGameConfig *source = Options.configs.GetGameConfig(i);
		Config config{g_configs.size(), to_utf8(source->szName), to_utf8(source->m_szModDir)};
		for (int file = 0; file < source->nGDFiles; ++file)
			config.fgds.push_back(to_utf8(source->GDFiles[file]));
		g_configs.push_back(std::move(config));
	}
}

void set_active()
{
	std::lock_guard lock(g_mutex);
	for (const auto &config : g_configs)
		if (Options.configs.GetGameConfig(static_cast<int>(config.index)) == g_pGameConfig) g_active = config;
}

Snapshot snapshot()
{
	std::lock_guard lock(g_mutex);
	return {g_configs, g_active, g_pending};
}
bool pending() { return g_pending; }

Config by_index(std::size_t index)
{
	return find([&](const Config &c) { return c.index == index; }, "Game configuration index is out of range.");
}
Config by_name(const std::string &name)
{
	return find([&](const Config &c) { return _stricmp(c.name.c_str(), name.c_str()) == 0; }, "Unknown game configuration name '" + name + "'.");
}
Config by_game_dir(const std::string &game_dir)
{
	const auto wanted = normalize_dir(game_dir);
	return find([&](const Config &c) { return normalize_dir(c.game_dir) == wanted; }, "Unknown game configuration directory '" + game_dir + "'.");
}

Config select(std::size_t index)
{
	Config config = by_index(index);
	if (!g_pending)
		throw std::runtime_error("No startup game-configuration selection is pending. To switch games, relaunch hammer_mcp with --game <config name or game_dir>.");
	// The dialog's own message loop delivers this call, so the dialog exists by then.
	mainthread::call([&] {
		if (!g_dialog) throw std::runtime_error("The startup game configuration has already been chosen.");
		g_dialog->Choose(Options.configs.GetGameConfig(static_cast<int>(index)));
	});
	return config;
}
} // namespace hm::gameconfig

namespace host
{
using namespace hm::gameconfig;

GameConfigPrompt::GameConfigPrompt(CEditGameConfigs &dialog)
{
	g_dialog = &dialog;
	g_pending = true;
	if (host::headless()) g_fallback = SetTimer(nullptr, 0, 10000, fallback);
}
GameConfigPrompt::~GameConfigPrompt()
{
	if (g_fallback) KillTimer(nullptr, g_fallback);
	g_fallback = 0;
	g_pending = false;
	g_dialog = nullptr;
}
} // namespace host
