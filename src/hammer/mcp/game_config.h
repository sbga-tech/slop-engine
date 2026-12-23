#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace hm::gameconfig
{
struct Config
{
	std::size_t index = 0; // Stable zero-based order in GameConfig.txt, not the sorted dialog row.
	std::string name;
	std::string game_dir;
	std::vector<std::string> fgds;
};

struct Snapshot
{
	std::vector<Config> configs;
	std::optional<Config> active_config;
	bool pending_selection = false;
};

// UI thread, after Hammer has read its options. Exposed strings are UTF-8.
void initialize();
// UI thread, once Hammer has chosen its configuration.
void set_active();

// Safe on any thread.
Snapshot snapshot();
bool pending();
Config by_index(std::size_t index);
Config by_name(const std::string &name);
Config by_game_dir(const std::string &game_dir);

// Worker thread. Closes the pending startup dialog with this configuration; does not wait for ready().
// Throws std::runtime_error with an actionable message if there is nothing to select.
Config select(std::size_t index);
} // namespace hm::gameconfig
