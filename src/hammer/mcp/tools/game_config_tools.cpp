#include "mcp/prelude.h"

#include <cstddef>
#include <exception>
#include <utility>

#include "mcp/game_config.h"
#include "mcp/host.h"
#include "mcp/tools.h"

namespace
{
mcp::json config_json(const hm::gameconfig::Config &config)
{
	return {{"index", config.index}, {"name", config.name}, {"game_dir", config.game_dir}, {"fgds", config.fgds}};
}

mcp::json state_json(const hm::gameconfig::Snapshot &state)
{
	return {{"active_config", state.active_config ? config_json(*state.active_config) : mcp::json(nullptr)},
	        {"ready", host::ready()}, {"pending_selection", state.pending_selection}};
}

void register_game_config_tools()
{
	mcp::Tool list;
	list.name = "game_config_list";
	list.description = "List GameConfig.txt configs/readiness/startup dialog. Headless: first file-order config; with -chooseconfig: dialog with 10s fallback.";
	list.input_schema = mcp::schema::object({});
	list.thread = mcp::Thread::Worker;
	list.requires_doc = false;
	list.available_before_ready = true;
	list.read_only = true;
	list.handler = [](const mcp::json &) {
		auto state = hm::gameconfig::snapshot();
		mcp::json configs = mcp::json::array();
		for (const auto &config : state.configs)
			configs.push_back(config_json(config));
		auto out = state_json(state);
		out["configs"] = std::move(configs);
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(list));

	mcp::Tool select;
	select.name = "game_config_select";
	select.description = "Choose pending startup config before ready via one selector; doesn't wait for readiness. Non-undoable; switch games via relaunch --game <name/game_dir>.";
	select.input_schema = mcp::schema::object({
	    {"name", mcp::schema::string("Exact config name; ignores case")},
	    {"index", mcp::schema::integer("0-based file order, not dialog row")},
	    {"game_dir", mcp::schema::string("GameDir; ignores case/slash direction/trailing slash")}});
	select.input_schema["properties"]["index"]["minimum"] = 0;
	select.input_schema["oneOf"] = mcp::json::array({
	    {{"required", mcp::json::array({"name"})}},
	    {{"required", mcp::json::array({"index"})}},
	    {{"required", mcp::json::array({"game_dir"})}}});
	select.thread = mcp::Thread::Worker;
	select.requires_doc = false;
	select.available_before_ready = true;
	select.handler = [](const mcp::json &args) {
		int selectors = static_cast<int>(args.contains("name")) + static_cast<int>(args.contains("index")) + static_cast<int>(args.contains("game_dir"));
		if (selectors != 1)
			throw mcp::ToolError("Provide exactly one of name, index or game_dir. Use game_config_list to find available configurations.");
		if (host::ready())
			throw mcp::ToolError("The startup game configuration has already been chosen. Switching games requires relaunching hammer_mcp with --game <config name or game_dir>.");
		try
		{
			hm::gameconfig::Config config;
			if (args.contains("name"))
				config = hm::gameconfig::by_name(mcp::args::str(args, "name"));
			else if (args.contains("game_dir"))
				config = hm::gameconfig::by_game_dir(mcp::args::str(args, "game_dir"));
			else
			{
				auto index = mcp::args::integer(args, "index");
				if (index < 0)
					throw mcp::ToolError("index must be a zero-based non-negative file-order index from game_config_list.");
				config = hm::gameconfig::by_index(static_cast<std::size_t>(index));
			}
			hm::gameconfig::select(config.index);
			auto out = state_json(hm::gameconfig::snapshot());
			out["selected_config"] = config_json(config);
			return mcp::Result().json(out);
		}
		catch (const mcp::ToolError &)
		{
			throw;
		}
		catch (const std::exception &error)
		{
			throw mcp::ToolError(error.what());
		}
	};
	mcp::register_tool(std::move(select));
}
} // namespace
HMCP_REGISTER_TOOLS(register_game_config_tools)
