#include "mcp/prelude.h"

// FGD, entity keyvalues, outputs, worldspawn and brush entity tools.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "mcp/core.h"
#include "mcp/entities.h"
#include "mcp/models.h"
#include "mcp/automation.h"
#include "mcp/tools.h"

using mcp::json;
using mcp::ToolError;
using namespace hm;

namespace
{
std::string lower(std::string s)
{
	for (char &c : s)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}
bool same(const std::string &a, const std::string &b) { return _stricmp(a.c_str(), b.c_str()) == 0; }
json vjson(Vec3 v) { return json::array({v.x, v.y, v.z}); }
int limit_arg(const json &a)
{
	int64_t n = mcp::args::integer_or(a, "limit", 50);
	if (n < 1 || n > 10000)
		throw ToolError("limit must be between 1 and 10000");
	return static_cast<int>(n);
}
int64_t offset_arg(const json &a)
{
	const int64_t offset = mcp::args::integer_or(a, "offset", 0);
	if (offset < 0)
		throw ToolError("offset must be nonnegative");
	return offset;
}
json detail_schema() { return mcp::schema::enumeration({"summary", "full"}, "full=keys/helpers/FGD help; default summary"); }
bool full_detail(const json &a) { return mcp::args::str_or(a, "detail", "summary") == "full"; }
json kv_schema() { return {{"type", "object"}, {"additionalProperties", {{"type", json::array({"string", "number", "boolean"})}}}}; }
json flags_schema() { return {{"description", "Replace mask: integer or FGD caption/bit array"}, {"anyOf", json::array({{{"type", "integer"}, {"minimum", 0}, {"maximum", 4294967295ULL}}, {{"type", "array"}, {"items", {{"type", json::array({"string", "integer"})}}}}})}}; }
json id_schema() { return {{"description", ""}, {"anyOf", json::array({{{"type", "integer"}}, {{"type", "string"}, {"enum", json::array({"worldspawn"})}}})}}; }
EditGameClass *target(MapDoc *d, const json &a)
{
	if (!a.contains("id"))
		throw ToolError("argument 'id' is required (entity id or worldspawn)");
	if (a.at("id").is_string() && a.at("id").get<std::string>() == "worldspawn")
		return doc::world(d);
	if (!a.at("id").is_number_integer())
		throw ToolError("id must be an integer entity id or worldspawn");
	return gameclass::require(d, a.at("id").get<int>());
}
std::vector<std::pair<std::string, std::string>> parse_kv(const json &a)
{
	std::vector<std::pair<std::string, std::string>> out;
	if (!a.contains("keyvalues"))
		return out;
	if (!a.at("keyvalues").is_object())
		throw ToolError("keyvalues must be an object");
	for (auto it = a.at("keyvalues").begin(); it != a.at("keyvalues").end(); ++it)
	{
		if (!it.value().is_primitive() || it.value().is_null())
			throw ToolError("keyvalues values must be strings, numbers or booleans");
		std::string v = it.value().is_string() ? it.value().get<std::string>() : it.value().is_boolean() ? (it.value().get<bool>() ? "1" : "0") : it.value().dump();
		if (it.key().empty() || it.key().size() >= 80 || v.size() >= 512 || it.key().find('\0') != std::string::npos || v.find('\0') != std::string::npos)
			throw ToolError("keyvalues require nonempty keys under 80 bytes and values under 512 bytes, without NUL bytes");
		if (same(it.key(), "id"))
			throw ToolError("id is assigned by Hammer and cannot be set through entity keyvalues");
		out.emplace_back(it.key(), std::move(v));
	}
	return out;
}
unsigned long parse_flags(const json &a, GameClassDef *c)
{
	const auto &v = a.at("spawnflags");
	if (v.is_number_integer())
	{
		int64_t n = v.get<int64_t>();
		if (n < 0 || static_cast<uint64_t>(n) > UINT32_MAX)
			throw ToolError("spawnflags must fit an unsigned 32-bit bitmask");
		return static_cast<unsigned long>(n);
	}
	if (!v.is_array())
		throw ToolError("spawnflags must be an integer bitmask or array of FGD flag captions / bit values");
	std::vector<std::string> names;
	for (const auto &item : v)
	{
		if (!item.is_string() && !item.is_number_integer())
			throw ToolError("spawnflags array entries must be strings or integer bit values");
		names.push_back(item.is_string() ? item.get<std::string>() : item.dump());
	}
	return fgd::spawnflags_from_names(c, names);
}
json entity_json(EditGameClass *gc, bool full = false)
{
	json out = {{"id", gameclass::id(gc)}, {"classname", gameclass::classname(gc)},
	    {"targetname", gameclass::get(gc, "targetname").value_or("")},
	    {"model", gameclass::get(gc, "model").value_or("")}, {"spawnflags", gameclass::spawnflags(gc)}};
	if (MapEntity *e = entity::cast(gameclass::owner(gc)))
		out["origin"] = vjson(entity::origin(e));
	if (full)
	{
		json kv = json::object(), helpers = json::array();
		for (const auto &[k, v] : gameclass::keyvalues(gc))
			kv[k] = v;
		for (MapClass *c : obj::children(gameclass::owner(gc)))
			if (obj::kind(c) == ObjKind::Helper)
				helpers.push_back({{"id", obj::id(c)}, {"class", obj::class_name(c)}});
		out["keyvalues"] = std::move(kv);
		out["helpers"] = std::move(helpers);
	}
	return out;
}
void apply_kv(EditGameClass *gc, const std::vector<std::pair<std::string, std::string>> &kv)
{
	// Rebuild helpers first, before applying any values that class defaults might replace.
	for (const auto &[k, v] : kv)
		if (same(k, "classname"))
			gameclass::set_classname(gc, v);
	for (const auto &[k, v] : kv)
		if (!same(k, "classname"))
			gameclass::set(gc, k, v);
}
Vec3 vector_text(const std::string &text, const char *key)
{
	Vec3 v;
	std::istringstream in(text);
	if (!(in >> v.x >> v.y >> v.z) || !(in >> std::ws).eof() || !std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
		throw ToolError(std::string(key) + " keyvalue must contain three finite numbers");
	return v;
}
void placement_bounds(GameClassDef *c, const std::vector<std::pair<std::string, std::string>> &kv, Vec3 &mins, Vec3 &maxs)
{
	if (fgd::placement_bounds(c, mins, maxs))
		return;
	std::string model;
	for (const auto &[k, v] : kv)
		if (same(k, "model"))
			model = v;
	if (model.empty())
		if (auto *v = fgd::var_find(c, "model"))
			model = fgd::var_default(v);
	if (model.empty())
		for (const auto &h : fgd::helpers(c))
			if (same(h.name, "studio") && !h.params.empty() && h.params[0].find(".mdl") != std::string::npos)
			{
				model = h.params[0];
				break;
			}
	if (!model.empty())
	{
		const auto info = hm::model::info(model, false);
		mins = info.mins;
		maxs = info.maxs;
	}
	else
		throw ToolError("align:bottom/drop_to_floor requires a model keyvalue, a studio helper model or FGD bounds for this entity");
}
json connection_json(const gameclass::Connection &c, size_t index)
{
	return {{"index", index}, {"output", c.output}, {"target", c.target}, {"input", c.input}, {"parameter", c.param}, {"delay", c.delay}, {"times_to_fire", c.times_to_fire}};
}
json connection_list(EditGameClass *gc)
{
	json out = json::array();
	for (const auto &c : gameclass::connections(gc))
		out.push_back(connection_json(c, out.size()));
	return out;
}
void changed(MapDoc *d, EditGameClass *gc)
{
	doc::update_object(d, gameclass::owner(gc));
}
void add_tool(const char *name, const char *description, json schema, mcp::Handler handler, bool read_only = false, bool needs_doc = true)
{
	mcp::Tool t;
	t.name = name;
	t.description = description;
	t.input_schema = std::move(schema);
	t.handler = std::move(handler);
	t.read_only = read_only;
	t.requires_doc = needs_doc;
	mcp::register_tool(std::move(t));
}
void register_entity_tools()
{
	using namespace mcp::schema;
	add_tool("entity_classes", "Search loaded FGD classes, including bases.", object({{"query", string("Case-insensitive name/help substring; empty=all")}, {"type", enumeration({"point", "solid", "base", "all"}, "(default all)")}, {"limit", integer("1..10000 (default 50)")}, {"offset", integer("0-based; default 0")}}), [](const json &a) {
		if (!fgd::loaded())
			throw ToolError("No FGD is loaded; select a game configuration containing hl2mp.fgd");
		std::string q = lower(mcp::args::str_or(a, "query", ""));
		std::string type = mcp::args::str_or(a, "type", "all");
		if (type != "all" && type != "point" && type != "solid" && type != "base")
			throw ToolError("type must be point, solid, base or all");
		int lim = limit_arg(a), total = 0;
		const int64_t offset = offset_arg(a);
		json classes = json::array();
		for (int i = 0; i < fgd::class_count(); ++i)
		{
			auto *c = fgd::class_at(i);
			std::string n = fgd::name(c), desc = fgd::description(c), t = fgd::type_name(fgd::type(c));
			if ((type != "all" && type != t) || (!q.empty() && lower(n).find(q) == std::string::npos && lower(desc).find(q) == std::string::npos))
				continue;
			if (total++ >= offset && classes.size() < static_cast<size_t>(lim))
				classes.push_back({{"classname", n}, {"type", t}});
		}
		return mcp::Result().json({{"total", total}, {"offset", offset}, {"results", classes}, {"truncated", offset < total && classes.size() < static_cast<size_t>(total - offset)}});
	}, true, false);

	add_tool("entity_class_info", "Read FGD keys/I/O.", object({{"classname", string("")}, {"detail", detail_schema()}}, {"classname"}), [](const json &a) {
		auto *c = fgd::require(mcp::args::str(a, "classname"));
		const bool full = full_detail(a);
		json vars = json::array(), inputs = json::array(), outputs = json::array(), helpers = json::array();
		for (int i = 0; i < fgd::var_count(c); ++i)
		{
			auto *v = fgd::var_at(c, i);
			if (!v) continue;
			json item = {{"key", fgd::var_name(v)}, {"type", fgd::var_type(v)}};
			if (full)
				item.update({{"name", fgd::var_long_name(v)}, {"description", fgd::var_description(v)}, {"default", fgd::var_default(v)}, {"read_only", fgd::var_read_only(v)}, {"reportable", fgd::var_reportable(v)}});
			if (full && (fgd::var_is_flags(v) || fgd::var_is_choices(v)))
			{
				item["items"] = json::array();
				for (const auto &choice : fgd::var_items(v))
					item["items"].push_back({{"value", choice.value}, {"caption", choice.caption}, {"default_on", choice.default_on}});
			}
			vars.push_back(std::move(item));
		}
		auto io = [full](GameClassIO *v) -> json { return full ? json{{"name", fgd::io_name(v)}, {"type", fgd::io_type(v)}, {"description", fgd::io_description(v)}} : json(fgd::io_name(v)); };
		for (int i = 0; i < fgd::input_count(c); ++i) inputs.push_back(io(fgd::input_at(c, i)));
		for (int i = 0; i < fgd::output_count(c); ++i) outputs.push_back(io(fgd::output_at(c, i)));
		json out = {{"classname", fgd::name(c)}, {"type", fgd::type_name(fgd::type(c))}, {"keys", vars}, {"inputs", inputs}, {"outputs", outputs}};
		if (full)
		{
			for (const auto &h : fgd::helpers(c)) helpers.push_back({{"name", h.name}, {"parameters", h.params}});
			uint8_t *color = fgd::color(c);
			out.update({{"description", fgd::description(c)}, {"bases", fgd::bases(c)}, {"color", json::array({color[0], color[1], color[2]})}, {"helpers", helpers}, {"npc", fgd::is_npc(c)}, {"filter", fgd::is_filter(c)}});
			Vec3 mins, maxs;
			if (fgd::bound_box(c, mins, maxs)) out["bounds"] = {{"mins", vjson(mins)}, {"maxs", vjson(maxs)}};
		}
		return mcp::Result().json(out);
	}, true, false);

	add_tool("entity_create", "Create/select point entity; placement uses FGD size, player feet, then model bounds.", object({{"classname", string("Solids: brush_to_entity")}, {"origin", vec3("World XYZ; default zeros")}, {"angles", vec3("[pitch,yaw,roll] degrees; default zeros")}, {"align", enumeration({"origin", "bottom"}, "bottom=rotated bounds bottom at origin.z; default origin")}, {"drop_to_floor", mcp::schema::boolean("Bottom on first world brush below origin; no hit errors; default false")}, {"keyvalues", kv_schema()}, {"spawnflags", flags_schema()}, {"detail", detail_schema()}}, {"classname"}), [](const json &a) {
		MapDoc *d = doc::require();
		std::string cn = mcp::args::str(a, "classname");
		auto *c = fgd::require(cn);
		if (fgd::type(c) != fgd::ClassType::Point) throw ToolError("entity_create requires a point class; use brush_to_entity for solid classes");
		auto kv = parse_kv(a);
		for (const auto &[k,v] : kv) if (same(k,"classname")) throw ToolError("Use the classname argument rather than keyvalues.classname");
		auto p = mcp::args::vec3_or(a, "origin", {0, 0, 0});
		auto ang = mcp::args::vec3_or(a, "angles", {0, 0, 0});
		Vec3 org{p.x, p.y, p.z}, angles{ang.x, ang.y, ang.z};
		for (const auto &[k, v] : kv)
		{
			if (same(k, "origin")) org = vector_text(v, "origin");
			if (same(k, "angles") && !a.contains("angles")) angles = vector_text(v, "angles");
		}
		const bool bottom = mcp::args::str_or(a, "align", "origin") == "bottom", drop = mcp::args::boolean_or(a, "drop_to_floor", false);
		if (bottom || drop)
		{
			Vec3 mins, maxs;
			placement_bounds(c, kv, mins, maxs);
			org = model::placement_origin(d, org, angles, mins, maxs, bottom, drop);
		}
		unsigned long flags = a.contains("spawnflags") ? parse_flags(a, c) : 0;
		MapEntity *e = entity::create_point(d, cn, org);
		if (!e) throw ToolError("Hammer could not create the entity");
		EditGameClass *gc = e;
		apply_kv(gc, kv);
		if (bottom || drop)
			gameclass::set(gc, "origin", std::format("{} {} {}", org.x, org.y, org.z));
		if (a.contains("angles")) gameclass::set(gc, "angles", std::format("{} {} {}", ang.x, ang.y, ang.z));
		if (a.contains("spawnflags")) gameclass::set_spawnflags(gc, flags);
		changed(d, gc);
		sel::set(d, {gameclass::owner(gc)});
		return mcp::Result().json(entity_json(gc, full_detail(a)));
	});

	add_tool("entity_set", "Edit values; classname retains point/solid type and model, recreates helpers. Cannot move entities: use objects_transform translate.", object({{"id", id_schema()}, {"keyvalues", kv_schema()}, {"remove_keys", array(string(""), "")}, {"spawnflags", flags_schema()}, {"detail", detail_schema()}}, {"id"}), [](const json &a) {
		MapDoc *d = doc::require();
		auto *gc = target(d, a);
		auto kv = parse_kv(a);
		// Hammer keeps an entity's position in the object itself; rewriting the "origin" keyvalue
		// changes the stored text without moving the entity (or its helpers/children).
		for (const auto &[k, v] : kv)
			if (same(k, "origin"))
				throw ToolError("entity_set cannot change origin (the keyvalue would not move the entity). Use objects_transform "
				                "{ids:[id], translate:[dx,dy,dz]} with the delta from the entity's current origin (entity_find/object_get report it).");
		std::vector<std::string> remove;
		if (a.contains("remove_keys"))
		{
			if (!a.at("remove_keys").is_array()) throw ToolError("remove_keys must be an array of key names");
			for (const auto &k : a.at("remove_keys"))
			{
				if (!k.is_string()) throw ToolError("remove_keys entries must be strings");
				std::string key = k.get<std::string>();
				if (same(key, "classname") || same(key, "id") || same(key, "origin")) throw ToolError("classname, id and origin cannot be removed");
				remove.push_back(std::move(key));
			}
		}
		auto *def = gameclass::def(gc);
		for (const auto &[k,v] : kv)
			if (same(k,"classname"))
			{
				if (obj::kind(gameclass::owner(gc)) == ObjKind::World) throw ToolError("The world's classname must remain worldspawn");
				def = fgd::require(v);
				auto *e = entity::cast(gameclass::owner(gc));
				if (fgd::type(def) == fgd::ClassType::Base || (entity::is_point(e) != (fgd::type(def) == fgd::ClassType::Point)))
					throw ToolError("New classname must have the same point/solid type; use brush_to_entity or entity_to_world to convert brushes");
			}
		unsigned long flags = a.contains("spawnflags") ? parse_flags(a, def) : 0;
		Undo undo(d, "Edit Entity");
		undo.keep(gameclass::owner(gc));
		apply_kv(gc, kv);
		for (const auto &k : remove) gameclass::remove(gc, k);
		if (a.contains("spawnflags")) gameclass::set_spawnflags(gc, flags);
		changed(d, gc);
		return mcp::Result().json(entity_json(gc, full_detail(a)));
	});

	add_tool("entity_find", "Find paged entities by case-insensitive exact filters.", object({{"classname", string("")}, {"targetname", string("")}, {"key", string("Require stored key")}, {"value", string("Requires key")}, {"limit", integer("1..10000 (default 50)")}, {"offset", integer("0-based; default 0")}, {"detail", detail_schema()}}), [](const json &a) {
		MapDoc *d = doc::require();
		if (a.contains("value") && !a.contains("key")) throw ToolError("value requires key");
		std::string cn = mcp::args::str_or(a,"classname",""), tn = mcp::args::str_or(a,"targetname",""), key = mcp::args::str_or(a,"key","");
		std::string value = mcp::args::str_or(a,"value","");
		if (a.contains("key") && key.empty()) throw ToolError("key must not be empty");
		int lim = limit_arg(a), total = 0;
		const int64_t offset = offset_arg(a);
		const bool full = full_detail(a);
		json found = json::array();
		obj::for_each_descendant(doc::world(d), [&](MapClass *o) {
			EditGameClass *gc = entity::cast(o);
			if (!gc) return true;
			if (a.contains("classname") && !same(cn, gameclass::classname(gc))) return true;
			if (a.contains("targetname") && !same(gameclass::get(gc,"targetname").value_or(""),tn)) return true;
			if (a.contains("key")) { auto v = gameclass::get(gc,key); if (!v || (a.contains("value") && !same(*v,value))) return true; }
			if (total++ >= offset && found.size() < static_cast<size_t>(lim)) found.push_back(entity_json(gc, full));
			return true;
		});
		return mcp::Result().json({{"total", total}, {"offset", offset}, {"results", found}, {"truncated", offset < total && found.size() < static_cast<size_t>(total - offset)}});
	}, true);

	add_tool("entity_io_list", "List outputs/incoming connections.", object({{"id", id_schema()}}, {"id"}), [](const json &a) {
		MapDoc *d = doc::require();
		auto *gc = target(d, a);
		json incoming = json::array();
		std::string tn = gameclass::get(gc,"targetname").value_or(""), cn = gameclass::classname(gc);
		obj::for_each_descendant(doc::world(d), [&](MapClass *o) {
			EditGameClass *source = entity::cast(o);
			if (!source) return true;
			size_t i = 0;
			for (const auto &c : gameclass::connections(source))
			{
				if ((!tn.empty() && same(c.target,tn)) || same(c.target,cn) || (source == gc && same(c.target,"!self")))
				{ json item = connection_json(c,i); item["source_id"] = gameclass::id(source); incoming.push_back(std::move(item)); }
				++i;
			}
			return true;
		});
		return mcp::Result().json({{"id", gameclass::id(gc)}, {"outputs", connection_list(gc)}, {"incoming", incoming}});
	}, true);

	add_tool("entity_io_add", "Append output connection.", object({{"id", id_schema()}, {"output", string("")}, {"target", string("Targetname/classname/special (e.g. !self)")}, {"input", string("")}, {"parameter", string("")}, {"delay", number("Seconds >=0; default 0")}, {"times_to_fire", integer("-1=unlimited, else positive; default -1")}}, {"id", "output", "target", "input"}), [](const json &a) {
		MapDoc *d = doc::require(); auto *gc = target(d,a);
		std::string output = mcp::args::str(a,"output"), dest = mcp::args::str(a,"target"), input = mcp::args::str(a,"input"), param = mcp::args::str_or(a,"parameter","");
		for (const auto *s : {&output,&dest,&input,&param}) if (s->size() > 255 || s->find('\0') != std::string::npos) throw ToolError("I/O fields must be at most 255 bytes without NUL bytes");
		if (output.empty() || dest.empty() || input.empty()) throw ToolError("output, target and input must not be empty");
		double delay = mcp::args::num_or(a,"delay",0); int64_t times = mcp::args::integer_or(a,"times_to_fire",-1);
		if (!std::isfinite(delay) || delay < 0 || delay > std::numeric_limits<float>::max()) throw ToolError("delay must be finite and nonnegative");
		if (times != -1 && (times < 1 || times > INT_MAX)) throw ToolError("times_to_fire must be -1 or a positive 32-bit integer");
		Undo undo(d,"Add Entity Output"); undo.keep(gameclass::owner(gc));
		gameclass::add_connection(gc,output,dest,input,param,static_cast<float>(delay),static_cast<int>(times));
		changed(d,gc);
		const size_t count = gameclass::connections(gc).size();
		return mcp::Result().json({{"id",gameclass::id(gc)}, {"index",count - 1}, {"outputs_count",count}});
	});

	json filters = object({{"index", integer("Zero-based entity_io_list index")}, {"output", string("")}, {"target", string("")}, {"input", string("")}, {"parameter", string("")}, {"delay", number("Seconds")}, {"times_to_fire", integer("")}});
	add_tool("entity_io_remove", "Remove outputs matching all filters (names ignore case); empty filters removes all.", object({{"id", id_schema()}, {"filters", filters}}, {"id", "filters"}), [](const json &a) {
		MapDoc *d=doc::require(); auto *gc=target(d,a); const json &f=a.at("filters");
		if (!f.is_object()) throw ToolError("filters must be an object");
		for (auto it=f.begin();it!=f.end();++it) if (it.key()!="index" && it.key()!="output" && it.key()!="target" && it.key()!="input" && it.key()!="parameter" && it.key()!="delay" && it.key()!="times_to_fire") throw ToolError("unknown connection filter: " + it.key());
		std::vector<EntityConnection *> matches;
		int i=0;
		for (const auto &c:gameclass::connections(gc))
		{
			bool match = !f.contains("index") || mcp::args::integer(f,"index")==i;
			for (const auto &[key,val] : {std::pair{"output",&c.output}, std::pair{"target",&c.target}, std::pair{"input",&c.input}})
				if (f.contains(key) && !same(mcp::args::str(f,key),*val)) match=false;
			if (f.contains("parameter") && mcp::args::str(f,"parameter")!=c.param) match=false;
			if (f.contains("delay") && static_cast<float>(mcp::args::num(f,"delay"))!=c.delay) match=false;
			if (f.contains("times_to_fire") && mcp::args::integer(f,"times_to_fire")!=c.times_to_fire) match=false;
			if (match) matches.push_back(c.conn);
			++i;
		}
		if (!matches.empty()) { Undo undo(d,"Remove Entity Outputs"); undo.keep(gameclass::owner(gc)); for (auto *c:matches) gameclass::remove_connection(gc,c); changed(d,gc); }
		return mcp::Result().json({{"id",gameclass::id(gc)}, {"removed",matches.size()}, {"outputs_count",gameclass::connections(gc).size()}});
	});

	add_tool("brush_to_entity", "Tie world brushes/groups to one solid FGD entity.", object({{"ids", ids("World solids/groups")}, {"classname", string("(default func_detail)")}, {"keyvalues", kv_schema()}}, {"ids"}), [](const json &a) {
		MapDoc *d=doc::require(); std::string cn=mcp::args::str_or(a,"classname","func_detail");
		if (fgd::type(fgd::require(cn))!=fgd::ClassType::Solid) throw ToolError("brush_to_entity requires a solid FGD class");
		auto kv=parse_kv(a); std::vector<MapClass *> objects;
		for (const auto &[k,v] : kv) if (same(k,"classname")) throw ToolError("Use the classname argument rather than keyvalues.classname");
		for (int id:mcp::args::ids(a,"ids"))
		{
			auto *o=obj::require_by_id(d,id);
			if (obj::kind(o)!=ObjKind::Solid && obj::kind(o)!=ObjKind::Group) throw ToolError("brush_to_entity ids must identify world solids or groups");
			for (auto *p=obj::parent(o);p;p=obj::parent(p)) if (entity::cast(p)) throw ToolError("brush is already inside an entity; use entity_to_world first");
			objects.push_back(o);
		}
		sel::set(d,objects);
		if (auto *scope=automation::Scope::current()) scope->set_message_box_answer(IDNO);
		if (!doc::send_command(ID_EDIT_TOENTITY)) throw ToolError("Hammer's To Entity command is unavailable for these objects");
		MapEntity *entity=nullptr;
		for (auto *o:sel::objects(d)) if (auto *e=hm::entity::cast(o)) { if (entity && entity!=e) throw ToolError("Hammer returned more than one tied entity"); entity=e; }
		if (!entity) throw ToolError("Hammer did not produce a brush entity; verify the selected ids contain solid brushes");
		EditGameClass *gc = entity; gameclass::set_classname(gc,cn); apply_kv(gc,kv); changed(d,gc);
		json out=entity_json(gc); out["children"]=json::array();
		for (auto *o:obj::children(gameclass::owner(gc))) if (obj::kind(o)==ObjKind::Solid || obj::kind(o)==ObjKind::Group) out["children"].push_back(obj::id(o));
		return mcp::Result().json(out);
	});

	add_tool("entity_to_world", "Untie brush entities to worldspawn.", object({{"ids", ids("Brush entities only")}}, {"ids"}), [](const json &a) {
		MapDoc *d=doc::require(); std::vector<MapClass *> objects;
		for (int id:mcp::args::ids(a,"ids")) { auto *o=obj::require_by_id(d,id); auto *e=entity::cast(o); if (!e || entity::is_point(e)) throw ToolError("entity_to_world requires brush entity ids, not point entities or solids"); objects.push_back(o); }
		sel::set(d,objects);
		if (!doc::send_command(ID_EDIT_TOWORLD)) throw ToolError("Hammer's To World command is unavailable for these entities");
		json out=json::array(); for (auto *o:sel::objects(d)) out.push_back(obj::id(o));
		return mcp::Result().json({{"ids",out}});
	});
}
} // namespace
HMCP_REGISTER_TOOLS(register_entity_tools);
