#include "mcp/prelude.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mcp/core.h"
#include "mcp/organize.h"
#include "mcp/organize_check.h"
#include "mcp/main_thread.h"
#include "mcp/tools.h"

namespace
{
using mcp::json;
using mcp::ToolError;
using hm::check::Problem;

struct CachedCheck
{
	bool available = false;
	bool visible_only = false;
	uintptr_t document = 0;
	uintptr_t world = 0;
	std::string path;
	std::string title;
	std::string snapshot;
	std::vector<Problem> problems;
};
CachedCheck cached;

// Hammer's serializer includes brush geometry, texture mapping, entity keys/I/O and group
// membership. Add transient visibility, visgroup membership, object IDs and bounds: these
// can affect a check without changing the serialized VMF (notably empty entities/helpers).
std::string snapshot(hm::MapDoc *d)
{
	auto *world = hm::doc::world(d);
	const auto roots = hm::obj::children(world);
	std::string data = roots.empty() ? std::string{} : hm::vmf::serialize(d, roots);
	json state = json::array();
	hm::obj::for_each_descendant(world, [&](hm::MapClass *o) {
		hm::Vec3 mins, maxs;
		hm::obj::bounds(o, mins, maxs);
		json item = {{"id", hm::obj::id(o)}, {"kind", hm::kind_name(hm::obj::kind(o))},
		             {"visible", hm::obj::visible(o)}, {"shown", o->IsUserVisGroupShown()},
		             {"auto_shown", o->IsAutoVisGroupShown()},
		             {"mins", {mins.x, mins.y, mins.z}}, {"maxs", {maxs.x, maxs.y, maxs.z}}};
		auto *parent = hm::obj::parent(o);
		item["parent"] = parent ? json(hm::obj::id(parent)) : json(nullptr);
		item["visgroups"] = json::array();
		for (auto *group : hm::obj::visgroups(o))
			item["visgroups"].push_back(hm::visgroup::id(group));
		if (auto *entity = hm::entity::cast(o))
		{
			item["classname"] = hm::entity::classname(entity);
			item["keys"] = hm::entity::keyvalues(entity);
		}
		state.push_back(std::move(item));
		return true;
	});
	data += state.dump();
	return data;
}

json problem_json(const Problem &p, size_t index)
{
	json out = {{"index", index}, {"type", hm::check::type_name(p.type)}, {"type_id", static_cast<int>(p.type)},
	            {"description", p.description}, {"ids", p.ids}, {"fixable", hm::check::fixable(p.type)}};
	if (p.face >= 0)
	{
		out["face"] = p.face;
		out["face_id"] = p.face_id;
	}
	if (p.point >= 0) out["point"] = p.point;
	if (!p.key.empty()) out["key"] = p.key;
	if (!p.value.empty()) out["value"] = p.value;
	return out;
}
json problems_json(const std::vector<Problem> &problems)
{
	json out = json::array();
	for (size_t i = 0; i < problems.size(); ++i)
		out.push_back(problem_json(problems[i], i));
	return out;
}
json result_json(const std::vector<Problem> &problems, bool visible_only)
{
	return {{"valid", problems.empty()}, {"count", problems.size()}, {"visible_only", visible_only}, {"problems", problems_json(problems)}};
}
// Output options shared by map_check and map_check_fix. Without any of them every problem is returned.
void add_output_options(json &schema)
{
	json types = json::array();
	for (int i = 0; i <= static_cast<int>(hm::check::Type::MultipleSuns); ++i)
		types.push_back(hm::check::type_name(static_cast<hm::check::Type>(i)));
	auto &properties = schema["properties"];
	properties["types"] = mcp::schema::array({{"type", "string"}, {"enum", std::move(types)}}, "Return only these types");
	properties["types"]["minItems"] = 1;
	properties["limit"] = mcp::schema::integer("Problems to return; default all");
	properties["limit"]["minimum"] = 0;
	properties["offset"] = mcp::schema::integer("Matching problems to skip; default 0");
	properties["offset"]["minimum"] = 0;
	properties["summary"] = mcp::schema::boolean("Only counts, no problems; default false");
}
json checked_json(const std::vector<Problem> &problems, bool visible_only, const json &args)
{
	std::map<std::string, size_t> counts;
	for (const auto &p : problems)
		++counts[hm::check::type_name(p.type)];
	json out = {{"valid", problems.empty()}, {"count", problems.size()}, {"types", counts}, {"visible_only", visible_only}};
	if (mcp::args::boolean_or(args, "summary", false))
		return out;

	std::set<std::string> wanted;
	if (args.contains("types"))
		for (const auto &type : args["types"]) wanted.insert(type.get<std::string>());
	const auto offset = static_cast<size_t>(mcp::args::integer_or(args, "offset", 0));
	const auto limit = args.contains("limit") ? static_cast<size_t>(mcp::args::integer(args, "limit")) : problems.size();
	size_t matched = 0;
	json list = json::array();
	for (size_t i = 0; i < problems.size(); ++i)
	{
		if (!wanted.empty() && !wanted.contains(hm::check::type_name(problems[i].type)))
			continue;
		if (matched++ >= offset && list.size() < limit)
			list.push_back(problem_json(problems[i], i));
	}
	if (args.contains("types") || args.contains("limit") || args.contains("offset"))
	{
		out["matched"] = matched;
		out["offset"] = offset;
		out["truncated"] = offset < matched && matched - offset > list.size();
	}
	out["problems"] = std::move(list);
	return out;
}
void remember(hm::MapDoc *d, std::vector<Problem> problems, bool visible_only)
{
	// Replace atomically after the snapshot succeeds; never make a failed check fixable.
	CachedCheck next;
	next.visible_only = visible_only;
	next.document = reinterpret_cast<uintptr_t>(d);
	next.world = reinterpret_cast<uintptr_t>(hm::doc::world(d));
	next.path = hm::doc::path(d);
	next.title = hm::doc::title(d);
	next.snapshot = snapshot(d);
	next.problems = std::move(problems);
	next.available = true;
	cached = std::move(next);
}
void require_fresh(hm::MapDoc *d)
{
	if (!cached.available)
		throw ToolError("Run map_check before map_check_fix to obtain problem indices.");
	if (cached.document != reinterpret_cast<uintptr_t>(d) || cached.world != reinterpret_cast<uintptr_t>(hm::doc::world(d)) ||
	    cached.path != hm::doc::path(d) || cached.title != hm::doc::title(d))
	{
		cached.available = false;
		throw ToolError("The active map is not the map checked previously; run map_check again.");
	}
	// The comparison is of IDs/values, never cached pointers. Rechecking also detects FGD,
	// material availability and visibility changes external to the serialized document.
	if (cached.snapshot != snapshot(d) || cached.problems != hm::check::run(d, cached.visible_only))
	{
		cached.available = false;
		throw ToolError("The map or its problems changed after map_check; run map_check again before fixing it.");
	}
	for (const auto &p : cached.problems)
		for (int id : p.ids)
			hm::obj::require_by_id(d, id);
}

void register_check_tools()
{
	{
		mcp::Tool t;
		t.name = "map_check";
		t.description = "Check map; caches 0-based problem indices for map_check_fix. Large maps: start with summary:true, then types/limit/offset; indices stay those of the full list.";
		t.read_only = true;
		t.input_schema = mcp::schema::object({{"visible_only", mcp::schema::boolean("Default false; visgroup checks exempt")}});
		add_output_options(t.input_schema);
		t.handler = [](const json &args) {
			return mainthread::call([&] {
				auto *d = hm::doc::require();
				const bool visible_only = mcp::args::boolean_or(args, "visible_only", false);
				cached.available = false;
				remember(d, hm::check::run(d, visible_only), visible_only);
				return mcp::Result().json(checked_json(cached.problems, visible_only, args));
			});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "map_check_fix";
		t.description = "Fix latest map_check; rejects stale/different maps; returns recheck with fresh indices.";
		t.destructive = true;
		t.input_schema = mcp::schema::object({
			{"indices", mcp::schema::array(mcp::schema::integer(""), "Nonempty 0-based indices; exclusive with all:true")},
			{"all", mcp::schema::boolean("Fix all; default false")}});
		add_output_options(t.input_schema);
		t.handler = [](const json &args) {
			return mainthread::call([&] {
				auto *d = hm::doc::require();
				const bool all = mcp::args::boolean_or(args, "all", false);
				if (all == args.contains("indices"))
					throw ToolError("Specify either indices:[problem indices] or all:true, not both.");
				require_fresh(d);
				std::vector<Problem> selected;
				if (all)
				{
					for (const auto &p : cached.problems)
						if (hm::check::fixable(p.type)) selected.push_back(p);
				}
				else
				{
					const auto indices = mcp::args::ids(args, "indices");
					std::set<int> unique;
					for (int index : indices)
					{
						if (index < 0 || static_cast<size_t>(index) >= cached.problems.size())
							throw ToolError(std::format("Problem index {} is out of range; run map_check for the current list.", index));
						if (unique.insert(index).second) selected.push_back(cached.problems[index]);
					}
				}
				const bool visible_only = cached.visible_only;
				cached.available = false; // A failed/partial native fix must never leave reusable indices.
				const auto fixed = hm::check::fix(d, selected, visible_only);
				remember(d, hm::check::run(d, visible_only), visible_only);
				json result = checked_json(cached.problems, visible_only, args);
				result["fixed"] = fixed.fixed;
				result["ids"] = fixed.ids;
				return mcp::Result().json(result);
			});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "solid_check";
		t.description = "Check solids (hidden too), preserving map_check cache.";
		t.read_only = true;
		t.input_schema = mcp::schema::object({{"ids", mcp::schema::ids("Nonempty solid IDs")}}, {"ids"});
		t.handler = [](const json &args) {
			return mainthread::call([&] {
				auto *d = hm::doc::require();
				const auto ids = mcp::args::ids(args, "ids");
				std::vector<hm::MapSolid *> requested;
				std::set<int> seen;
				for (int id : ids)
				{
					if (!seen.insert(id).second) continue;
					auto *s = hm::solid::cast(hm::obj::require_by_id(d, id));
					if (!s) throw ToolError(std::format("Object {} is not a solid.", id));
					requested.push_back(s);
				}
				auto problems = hm::check::check_solids(d, requested);
				json solids = json::array();
				for (auto *s : requested)
				{
					const int id = hm::obj::id(s);
					json indices = json::array();
					for (size_t i = 0; i < problems.size(); ++i)
						if (problems[i].ids.front() == id) indices.push_back(i);
					solids.push_back({{"id", id}, {"valid", indices.empty()}, {"problem_indices", std::move(indices)}});
				}
				json result = result_json(problems, false);
				result["solids"] = std::move(solids);
				return mcp::Result().json(result);
			});
		};
		mcp::register_tool(std::move(t));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_check_tools);
