#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "mcp/core.h"
#include "mcp/organize.h"
#include "mcp/tools.h"

namespace object_tools
{
using mcp::json;

inline std::string lower(std::string value)
{
	for (char &c : value)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return value;
}

inline json vector_json(hm::Vec3 value) { return json::array({value.x, value.y, value.z}); }

inline hm::Vec3 vector_arg(const json &args, const char *key)
{
	auto value = mcp::args::vec3(args, key);
	if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
		throw mcp::ToolError(std::string("argument '") + key + "' must contain finite coordinates");
	return {value.x, value.y, value.z};
}

struct Box
{
	hm::Vec3 mins, maxs;
};

inline json box_schema(const char *description)
{
	auto schema = mcp::schema::object({
	    {"mins", mcp::schema::vec3("")},
	    {"maxs", mcp::schema::vec3("")},
	}, {"mins", "maxs"});
	schema["description"] = description;
	return schema;
}

inline Box box_arg(const json &args, const char *key)
{
	const auto &value = args.at(key);
	if (!value.is_object())
		throw mcp::ToolError(std::string("argument '") + key + "' must be {mins:[x,y,z],maxs:[x,y,z]}");
	Box box{vector_arg(value, "mins"), vector_arg(value, "maxs")};
	if (box.mins.x > box.maxs.x || box.mins.y > box.maxs.y || box.mins.z > box.maxs.z)
		throw mcp::ToolError(std::string("argument '") + key + "' has a minimum greater than its maximum");
	return box;
}

inline Box bounds(hm::MapClass *object)
{
	Box result;
	hm::obj::bounds(object, result.mins, result.maxs);
	return result;
}

inline json box_json(const Box &box) { return {{"mins", vector_json(box.mins)}, {"maxs", vector_json(box.maxs)}}; }

inline std::optional<Box> combined_bounds(const std::vector<hm::MapClass *> &objects)
{
	if (objects.empty())
		return std::nullopt;
	Box result = bounds(objects.front());
	for (size_t i = 1; i < objects.size(); ++i)
	{
		Box box = bounds(objects[i]);
		result.mins.x = std::min(result.mins.x, box.mins.x);
		result.mins.y = std::min(result.mins.y, box.mins.y);
		result.mins.z = std::min(result.mins.z, box.mins.z);
		result.maxs.x = std::max(result.maxs.x, box.maxs.x);
		result.maxs.y = std::max(result.maxs.y, box.maxs.y);
		result.maxs.z = std::max(result.maxs.z, box.maxs.z);
	}
	return result;
}

inline json ids_json(const std::vector<hm::MapClass *> &objects)
{
	json ids = json::array();
	for (auto *object : objects)
		ids.push_back(hm::obj::id(object));
	return ids;
}

inline bool editable_kind(hm::MapClass *object)
{
	auto kind = hm::obj::kind(object);
	return kind == hm::ObjKind::Solid || kind == hm::ObjKind::Entity || kind == hm::ObjKind::Group;
}

inline void require_editable(hm::MapClass *object)
{
	if (!editable_kind(object))
		throw mcp::ToolError("object " + std::to_string(hm::obj::id(object)) + " is not a solid, entity or group; pass editable map object ids");
}

// Never transform, serialize or delete a child twice when its ancestor was also requested.
inline std::vector<hm::MapClass *> roots(const std::vector<hm::MapClass *> &objects)
{
	std::unordered_set<hm::MapClass *> requested(objects.begin(), objects.end()), emitted;
	std::vector<hm::MapClass *> result;
	result.reserve(objects.size());
	for (auto *object : objects)
	{
		bool nested = false;
		for (auto *parent = hm::obj::parent(object); parent; parent = hm::obj::parent(parent))
			if (requested.contains(parent))
			{
				nested = true;
				break;
			}
		if (!nested && emitted.insert(object).second)
			result.push_back(object);
	}
	return result;
}

inline std::vector<hm::MapClass *> resolve(hm::MapDoc *doc, const json &args, bool allow_empty = false)
{
	bool explicit_ids = mcp::args::has(args, "ids");
	bool selection = mcp::args::boolean_or(args, "selection", !explicit_ids);
	if (explicit_ids && selection)
		throw mcp::ToolError("pass 'ids' or 'selection:true', not both");
	if (!explicit_ids && !selection)
		throw mcp::ToolError("pass 'ids' or use 'selection:true'");
	std::vector<hm::MapClass *> result;
	if (explicit_ids)
		for (int id : mcp::args::ids_or_empty(args, "ids"))
			result.push_back(hm::obj::require_by_id(doc, id));
	else
		result = hm::sel::objects(doc);
	for (auto *object : result)
		require_editable(object);
	result = roots(result);
	if (!allow_empty && result.empty())
		throw mcp::ToolError("no objects to operate on: pass nonempty 'ids' or select objects first");
	return result;
}

inline json summary(hm::MapClass *object)
{
	auto *parent = hm::obj::parent(object);
	json result = {
	    {"id", hm::obj::id(object)},
	    {"kind", hm::kind_name(hm::obj::kind(object))},
	    {"class", hm::obj::class_name(object)},
	    {"parent", parent ? json(hm::obj::id(parent)) : json(nullptr)},
	    {"bounds", box_json(bounds(object))},
	    {"visible", hm::obj::visible(object)},
	};
	if (auto *entity = hm::entity::cast(object))
	{
		result["classname"] = hm::entity::classname(entity);
		result["name"] = hm::entity::get(entity, "targetname").value_or("");
		if (auto model = hm::entity::get(entity, "model"); model && !model->empty()) result["model"] = *model;
	}
	json visgroups = json::array();
	for (auto *group : hm::obj::visgroups(object))
		visgroups.push_back({{"id", hm::visgroup::id(group)}, {"name", hm::visgroup::name(group)}});
	result["visgroups"] = std::move(visgroups);
	return result;
}

inline json summaries(const std::vector<hm::MapClass *> &objects)
{
	json result = json::array();
	for (auto *object : objects)
		result.push_back(summary(object));
	return result;
}

inline json selection_result(hm::MapDoc *doc, bool full = false)
{
	auto objects = hm::sel::objects(doc);
	auto box = combined_bounds(objects);
	json faces = json::array();
	for (auto *face : hm::sel::faces(doc))
		faces.push_back(hm::face::id(face));
	json result = {{"ids", ids_json(objects)}, {"count", objects.size()}, {"bounds", box ? box_json(*box) : json(nullptr)}, {"faces", std::move(faces)}};
	if (full) result["objects"] = summaries(objects);
	return result;
}

inline hm::sel::Mode selection_mode(const json &args)
{
	std::string mode = mcp::args::str_or(args, "mode", "replace");
	if (mode == "replace") return hm::sel::Mode::Replace;
	if (mode == "add") return hm::sel::Mode::Add;
	if (mode == "remove") return hm::sel::Mode::Remove;
	if (mode == "toggle") return hm::sel::Mode::Toggle;
	throw mcp::ToolError("argument 'mode' must be replace, add, remove or toggle");
}

inline json filter_schema()
{
	return mcp::schema::object({
	    {"kind", mcp::schema::enumeration({"world", "solid", "entity", "group", "helper", "other"}, "Default solid/entity/group.")},
	    {"classname", mcp::schema::string("Caseless exact.")},
	    {"name", mcp::schema::string("Caseless targetname substring.")},
	    {"substring", mcp::schema::string("Caseless targetname/classname/RTTI.")},
	    {"visgroup", {{"oneOf", json::array({mcp::schema::integer(""), mcp::schema::string("")})}, {"description", "Id/unique caseless name; auto too."}}},
	    {"in_box", box_schema("World AABB inside, inclusive.")},
	    {"touching_box", box_schema("World AABB overlap, inclusive.")},
	    {"selected_only", mcp::schema::boolean("")},
	    {"visible_only", mcp::schema::boolean("")},
	    {"limit", mcp::schema::integer("Default 50.")},
	    {"offset", mcp::schema::integer("Depth-first; default 0.")},
	});
}

struct Matches
{
	std::vector<hm::MapClass *> objects;
	size_t total = 0;
	size_t offset = 0;
};

inline Matches find(hm::MapDoc *doc, const json &args)
{
	std::string kind = mcp::args::str_or(args, "kind", "");
	if (!kind.empty() && kind != "world" && kind != "solid" && kind != "entity" && kind != "group" && kind != "helper" && kind != "other")
		throw mcp::ToolError("argument 'kind' must be world, solid, entity, group, helper or other");
	std::string classname = lower(mcp::args::str_or(args, "classname", ""));
	std::string name = lower(mcp::args::str_or(args, "name", ""));
	std::string substring = lower(mcp::args::str_or(args, "substring", ""));
	bool selected_only = mcp::args::boolean_or(args, "selected_only", false);
	bool visible_only = mcp::args::boolean_or(args, "visible_only", false);
	auto limit = mcp::args::integer_or(args, "limit", 50);
	auto offset = mcp::args::integer_or(args, "offset", 0);
	if (limit <= 0 || offset < 0)
		throw mcp::ToolError("'limit' must be positive and 'offset' must be nonnegative");
	std::optional<Box> inside, touching;
	if (mcp::args::has(args, "in_box")) inside = box_arg(args, "in_box");
	if (mcp::args::has(args, "touching_box")) touching = box_arg(args, "touching_box");
	hm::VisGroup *visgroup = nullptr;
	if (mcp::args::has(args, "visgroup"))
	{
		const auto &value = args.at("visgroup");
		if (value.is_string())
			visgroup = hm::visgroup::find(doc, value.get<std::string>());
		else if (value.is_number_integer() && value.get<int64_t>() >= 0 && value.get<uint64_t>() <= std::numeric_limits<unsigned>::max())
			visgroup = hm::visgroup::find(doc, value.get<unsigned>());
		else
			throw mcp::ToolError("argument 'visgroup' must be a visgroup id or name");
		if (!visgroup)
			throw mcp::ToolError("no matching visgroup; use visgroup_list to find an existing id or name");
	}
	std::unordered_set<hm::MapClass *> selected;
	if (selected_only)
	{
		auto selection = hm::sel::objects(doc);
		selected.insert(selection.begin(), selection.end());
	}
	Matches result;
	result.offset = static_cast<size_t>(offset);
	auto visit = [&](hm::MapClass *object) {
		if (kind.empty() ? !editable_kind(object) : kind != hm::kind_name(hm::obj::kind(object))) return true;
		if (selected_only && !selected.contains(object)) return true;
		if (visible_only && !hm::obj::visible(object)) return true;
		if (visgroup && !hm::visgroup::contains(object, visgroup)) return true;
		if (!classname.empty() || !name.empty() || !substring.empty())
		{
			auto *entity = hm::entity::cast(object);
			std::string object_class = entity ? lower(hm::entity::classname(entity)) : "";
			std::string object_name = entity ? lower(hm::entity::get(entity, "targetname").value_or("")) : "";
			if (!classname.empty() && object_class != classname) return true;
			if (!name.empty() && object_name.find(name) == std::string::npos) return true;
			if (!substring.empty() && object_class.find(substring) == std::string::npos && object_name.find(substring) == std::string::npos && lower(hm::obj::class_name(object)).find(substring) == std::string::npos) return true;
		}
		if (inside || touching)
		{
			Box box = bounds(object);
			if (inside && (box.mins.x < inside->mins.x || box.mins.y < inside->mins.y || box.mins.z < inside->mins.z || box.maxs.x > inside->maxs.x || box.maxs.y > inside->maxs.y || box.maxs.z > inside->maxs.z)) return true;
			if (touching && (box.maxs.x < touching->mins.x || box.maxs.y < touching->mins.y || box.maxs.z < touching->mins.z || box.mins.x > touching->maxs.x || box.mins.y > touching->maxs.y || box.mins.z > touching->maxs.z)) return true;
		}
		if (result.total >= result.offset && result.objects.size() < static_cast<uint64_t>(limit))
			result.objects.push_back(object);
		++result.total;
		return true;
	};
	auto *world = hm::doc::world(doc);
	if (kind == "world") visit(world);
	else hm::obj::for_each_descendant(world, visit);
	return result;
}
} // namespace object_tools
