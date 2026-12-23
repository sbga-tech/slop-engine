#include "mcp/prelude.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "mcp/core.h"
#include "mcp/entities.h"
#include "mcp/models.h"
#include "mcp/tools.h"

namespace
{
using mcp::json;
using mcp::ToolError;
using namespace hm;

json vector_json(Vec3 v) { return json::array({v.x, v.y, v.z}); }
json bounds_json(Vec3 mins, Vec3 maxs) { return {{"mins", vector_json(mins)}, {"maxs", vector_json(maxs)}}; }

Vec3 vector_arg(const json &a, const char *key, bool required = false)
{
	const auto v = required ? mcp::args::vec3(a, key) : mcp::args::vec3_or(a, key, {0, 0, 0});
	if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
		throw ToolError(std::format("argument '{}' must contain three finite numbers", key));
	return {v.x, v.y, v.z};
}

int skin_arg(const json &a)
{
	const int64_t skin = mcp::args::integer_or(a, "skin", 0);
	if (skin < 0 || skin > std::numeric_limits<int>::max())
		throw ToolError("skin must be a nonnegative integer (use model_info to list the available skins)");
	return static_cast<int>(skin);
}

std::string vector_text(Vec3 v) { return std::format("{} {} {}", v.x, v.y, v.z); }

std::vector<std::pair<std::string, std::string>> keyvalues_arg(const json &a)
{
	std::vector<std::pair<std::string, std::string>> values;
	if (!mcp::args::has(a, "keyvalues"))
		return values;
	const json &kv = a.at("keyvalues");
	if (!kv.is_object())
		throw ToolError("keyvalues must be an object mapping entity keys to strings, numbers or booleans");
	for (auto it = kv.begin(); it != kv.end(); ++it)
	{
		std::string key = it.key();
		std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (key.empty())
			throw ToolError("keyvalues cannot contain an empty key");
		if (key == "classname" || key == "origin" || key == "angles" || key == "model" || key == "skin")
			throw ToolError(std::format("keyvalues cannot override '{}'; use its explicit model_place argument", it.key()));
		const json &value = it.value();
		if (value.is_string())
			values.emplace_back(it.key(), value.get<std::string>());
		else if (value.is_boolean())
			values.emplace_back(it.key(), value.get<bool>() ? "1" : "0");
		else if (value.is_number())
			values.emplace_back(it.key(), value.dump());
		else
			throw ToolError(std::format("keyvalues '{}' must be a string, number or boolean", it.key()));
	}
	return values;
}

json info_json(const model::Info &info, bool full)
{
	json out = {{"model", info.model}, {"static_prop_capable", info.static_prop_capable},
	    {"studio_static_prop", info.studio_static_prop}, {"has_physics", info.has_physics}, {"recommended_classname", info.recommended_classname},
	    {"bounds", bounds_json(info.mins, info.maxs)}, {"skins", info.skins}, {"bones", info.bones}};
	if (!full)
		return out;
	json groups = json::array();
	for (size_t i = 0; i < info.bodygroups.size(); ++i)
	{
		const auto &group = info.bodygroups[i];
		groups.push_back({{"index", i}, {"name", group.name}, {"base", group.base}, {"models", group.models}});
	}
	json sequences = json::array();
	for (size_t i = 0; i < info.sequences.size(); ++i)
	{
		const auto &sequence = info.sequences[i];
		sequences.push_back({{"index", i}, {"name", sequence.name}, {"activity", sequence.activity},
		    {"flags", sequence.flags}, {"bounds", bounds_json(sequence.mins, sequence.maxs)}});
	}
	out.update({
	    {"name", info.name},
	    {"version", info.version},
	    {"checksum", info.checksum},
	    {"flags", info.flags},
	    {"hull_bounds", bounds_json(info.hull_mins, info.hull_maxs)},
	    {"bones", info.bones},
	    {"skins", info.skins},
	    {"materials", info.materials},
	    {"material_paths", info.material_paths},
	    {"skin_materials", info.skin_materials},
	    {"bodygroups", groups},
	    {"sequences", sequences},
	    {"sequences_scope", "local"},
	});
	return out;
}

void register_model_tools()
{
	{
		mcp::Tool t;
		t.name = "model_search";
		t.description = "Search GAME .mdl paths; recursive, case-insensitive, sorted.";
		t.input_schema = mcp::schema::object({
		    {"query", mcp::schema::string("Path substring; empty=all")},
		    {"folder", mcp::schema::string("models/ optional; default models")},
		    {"limit", mcp::schema::integer("1..1000 (default 50)")},
		    {"offset", mcp::schema::integer("0-based; default 0")},
		    {"details", mcp::schema::boolean("Add flags/recommended class")},
		});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			const int64_t limit = mcp::args::integer_or(a, "limit", 50);
			const int64_t offset = mcp::args::integer_or(a, "offset", 0);
			if (limit < 1 || limit > 1000)
				throw ToolError("limit must be between 1 and 1000");
			if (offset < 0)
				throw ToolError("offset must be nonnegative");
			const auto result = model::search(mcp::args::str_or(a, "query", ""), mcp::args::str_or(a, "folder", "models"), static_cast<size_t>(offset), static_cast<size_t>(limit));
			json results = json::array();
			for (const std::string &name : result.models)
			{
				json item = {{"model", name}};
				if (mcp::args::boolean_or(a, "details", false))
				{
					const auto info = model::info(name, false);
					item.update({{"static_prop_capable", info.static_prop_capable}, {"has_physics", info.has_physics},
					    {"recommended_classname", info.recommended_classname}});
				}
				results.push_back(std::move(item));
			}
			return mcp::Result().json({{"total", result.total}, {"offset", offset}, {"results", std::move(results)},
			    {"truncated", static_cast<size_t>(offset) < result.total && result.models.size() < result.total - static_cast<size_t>(offset)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "model_info";
		t.description = "Model metadata; static_prop_capable=$staticprop + prop_data.allowstatic. Missing/error models fail.";
		t.input_schema = mcp::schema::object({
		    {"model", mcp::schema::string("Game-relative; models/ and .mdl optional")},
		    {"detail", mcp::schema::enumeration({"summary", "full"}, "full=hulls/materials/bodygroups/sequences; default summary")},
		}, {"model"});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			const bool full = mcp::args::str_or(a, "detail", "summary") == "full";
			return mcp::Result().json(info_json(model::info(mcp::args::str(a, "model"), full), full));
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "model_preview";
		t.description = "Auto-framed PNG: bind pose, bodygroup 0, no map objects.";
		t.input_schema = mcp::schema::object({
		    {"model", mcp::schema::string("Game-relative")},
		    {"skin", mcp::schema::integer("0-based; default 0")},
		    {"angles", mcp::schema::vec3("[pitch,yaw,roll] degrees; default zeros")},
		    {"size", mcp::schema::integer("Pixels 32..2048; default 512")},
		}, {"model"});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			const int64_t size = mcp::args::integer_or(a, "size", 512);
			if (size < 32 || size > 2048)
				throw ToolError("size must be between 32 and 2048 pixels");
			const std::string filename = model::path(mcp::args::str(a, "model"));
			const int skin = skin_arg(a);
			const Vec3 angles = vector_arg(a, "angles");
			auto png = model::preview(filename, skin, angles, static_cast<int>(size));
			return mcp::Result().json({{"model", filename}, {"skin", skin}, {"angles", vector_json(angles)},
			    {"width", size}, {"height", size}, {"pose", "bind"}, {"body", 0}}).image_png(png);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "model_place";
		t.description = "Create/select model; auto=compiler-safe prop_static, game's physics class, or prop_dynamic if no physics.";
		t.input_schema = mcp::schema::object({
		    {"model", mcp::schema::string("Game-relative")},
		    {"origin", mcp::schema::vec3("World XYZ, unsnapped map units")},
		    {"angles", mcp::schema::vec3("[pitch,yaw,roll] degrees; default zeros")},
		    {"classname", mcp::schema::string("FGD point class; default auto; prop_static needs static_prop_capable")},
		    {"align", mcp::schema::enumeration({"origin", "bottom"}, "bottom=FGD size/player feet/model bounds at origin.z; default origin")},
		    {"drop_to_floor", mcp::schema::boolean("Bottom on first world brush below origin; no hit errors; default false")},
		    {"skin", mcp::schema::integer("0-based; default 0")},
		    {"keyvalues", {{"type", "object"}, {"description", "Booleans=1/0; no model/origin/angles/classname/skin overrides"},
		        {"additionalProperties", {{"type", json::array({"string", "number", "boolean"})}}}}},
		}, {"model", "origin"});
		t.handler = [](const json &a) {
			const std::string filename = model::path(mcp::args::str(a, "model"));
			std::string classname = mcp::args::str_or(a, "classname", "auto");
			Vec3 origin = vector_arg(a, "origin", true);
			const Vec3 angles = vector_arg(a, "angles");
			const int skin = skin_arg(a);
			const auto keyvalues = keyvalues_arg(a);
			const auto info = model::info(filename, false);
			if (skin >= info.skins)
				throw ToolError(std::format("skin {} is outside this model's range 0..{} (use model_info)", skin, info.skins - 1));
			if (_stricmp(classname.c_str(), "auto") == 0)
				classname = info.recommended_classname;
			if (_stricmp(classname.c_str(), "prop_static") == 0 && !info.static_prop_capable)
				throw ToolError(std::format("'{}' cannot use prop_static: it lacks $staticprop or its prop_data forbids static use (VBSP would delete it). "
				    "Use classname:auto ({}), prop_dynamic{}.", filename, info.recommended_classname,
				    info.has_physics ? ", or a prop_physics class from entity_classes" : ""));
			GameClassDef *definition = fgd::require(classname);
			if (fgd::type(definition) != fgd::ClassType::Point)
				throw ToolError("classname must be an FGD point entity, not a brush entity or base class");
			MapDoc *d = doc::require();
			Vec3 mins = info.mins, maxs = info.maxs;
			fgd::placement_bounds(definition, mins, maxs); // No class size/player feet leaves model bounds intact.
			origin = model::placement_origin(d, origin, angles, mins, maxs,
			    mcp::args::str_or(a, "align", "origin") == "bottom", mcp::args::boolean_or(a, "drop_to_floor", false));
			// CreateEntity establishes the undo mark and KeepNew before the remaining keys are
			// applied; undo/redo therefore owns the finished entity and all model helpers together.
			MapEntity *placed = entity::create_point(d, classname, origin);
			if (!placed)
				throw ToolError("Hammer could not create the model entity");
			auto *object = static_cast<MapClass *>(placed);
			EditGameClass *gc = gameclass::of(object);
			gameclass::set(gc, "model", filename);
			gameclass::set(gc, "angles", vector_text(angles));
			gameclass::set(gc, "skin", std::to_string(skin));
			for (const auto &[key, value] : keyvalues)
				gameclass::set(gc, key, value);
			doc::update_object(d, object);
			sel::set(d, {object});
			const int id = obj::id(object);
			return mcp::Result().json({{"id", id}, {"ids", json::array({id})}, {"classname", classname}, {"model", filename},
			    {"origin", vector_json(origin)}, {"angles", vector_json(angles)}, {"skin", skin}});
		};
		mcp::register_tool(std::move(t));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_model_tools);
