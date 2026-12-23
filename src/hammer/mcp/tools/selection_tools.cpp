#include "mcp/prelude.h"

#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include "mcp/core.h"
#include "mcp/tools.h"
#include "mcp/tools/object_helpers.h"

namespace
{
using mcp::json;
using mcp::ToolError;
using namespace hm;
namespace helpers = object_tools;

void register_selection_tools()
{
	{
		mcp::Tool tool;
		tool.name = "selection_get";
		tool.description = "Ids/count/bounds(null if empty),face-edit ids in Hammer order; summary default; full adds object summaries.";
		tool.input_schema = mcp::schema::object({{"detail", mcp::schema::enumeration({"summary", "full"}, "")}});
		tool.read_only = true;
		tool.handler = [](const json &args) { return mcp::Result().json(helpers::selection_result(doc::require(), mcp::args::str_or(args, "detail", "summary") == "full")); };
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "selection_set";
		tool.description = "Solid/entity/group ids; atomic. Default replace; replace+[] clears.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("")},
		    {"mode", mcp::schema::enumeration({"replace", "add", "remove", "toggle"}, "")},
		}, {"ids"});
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			if (!mcp::args::has(args, "ids")) throw ToolError("missing required argument 'ids'");
			auto mode = helpers::selection_mode(args);
			std::vector<MapClass *> objects;
			std::unordered_set<MapClass *> seen;
			for (int id : mcp::args::ids_or_empty(args, "ids"))
			{
				auto *object = obj::require_by_id(doc, id);
				helpers::require_editable(object);
				if (seen.insert(object).second) objects.push_back(object);
			}
			sel::set(doc, objects, mode);
			return mcp::Result().json(helpers::selection_result(doc));
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "selection_clear";
		tool.description = "Objects/faces; non-undoable.";
		tool.input_schema = mcp::schema::object({});
		tool.handler = [](const json &) {
			auto *doc = doc::require();
			sel::clear(doc);
			sel::set_faces(doc, {}, sel::Mode::Replace);
			return mcp::Result().json(helpers::selection_result(doc));
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "select_where";
		tool.description = "AND filters/box; no duplicate top/nested keys. Defaults:mode=replace,limit=all. box=world bounds; touching intersects,else contains.";
		tool.input_schema = helpers::filter_schema();
		auto &properties = tool.input_schema["properties"];
		properties["filters"] = helpers::filter_schema();
		properties["limit"] = mcp::schema::integer("");
		properties["filters"]["properties"]["limit"] = properties["limit"];
		properties["box"] = helpers::box_schema("");
		properties["touching"] = mcp::schema::boolean("");
		properties["mode"] = mcp::schema::enumeration({"replace", "add", "remove", "toggle"}, "");
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			auto mode = helpers::selection_mode(args);
			json filters = args;
			filters.erase("filters");
			filters.erase("mode");
			filters.erase("box");
			filters.erase("touching");
			if (mcp::args::has(args, "filters"))
			{
				if (!args.at("filters").is_object()) throw ToolError("argument 'filters' must be an object");
				for (const auto &[key, value] : args.at("filters").items())
				{
					if (filters.contains(key)) throw ToolError("filter '" + key + "' was supplied both directly and inside filters");
					filters[key] = value;
				}
			}
			bool touching = mcp::args::boolean_or(args, "touching", false);
			if (mcp::args::has(args, "box"))
			{
				const char *key = touching ? "touching_box" : "in_box";
				if (filters.contains(key)) throw ToolError(std::string("use 'box' or '") + key + "', not both");
				filters[key] = args.at("box");
			}
			else if (mcp::args::has(args, "touching")) throw ToolError("argument 'touching' requires 'box'");
			if (!mcp::args::has(filters, "limit")) filters["limit"] = std::numeric_limits<int64_t>::max();
			auto matches = helpers::find(doc, filters);
			for (auto *object : matches.objects) helpers::require_editable(object);
			auto matched_ids = helpers::ids_json(matches.objects);
			sel::set(doc, matches.objects, mode);
			json result = helpers::selection_result(doc);
			result["matched_ids"] = std::move(matched_ids);
			result["total"] = matches.total;
			result["offset"] = matches.offset;
			return mcp::Result().json(result);
		};
		mcp::register_tool(std::move(tool));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_selection_tools);
