#include "mcp/prelude.h"

// Brush creation, native CSG, topology inspection and undoable geometry editing.
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mcp/brushes.h"
#include "mcp/tools.h"

using mcp::json;
using mcp::ToolError;
using namespace hm;

namespace
{
using Owned = std::unique_ptr<MapClass>;
Owned own(MapSolid *s) { return Owned(s); }
MapSolid *solid_of(const Owned &o) { return static_cast<MapSolid *>(o.get()); }

json vector_json(const Vec3 &v) { return json::array({v.x, v.y, v.z}); }
Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

float number_arg(const json &a, const char *key, float fallback)
{
	double v = mcp::args::num_or(a, key, fallback);
	if (!std::isfinite(v) || std::abs(v) > std::numeric_limits<float>::max())
		throw ToolError(std::format("argument '{}' must be a finite number", key));
	return static_cast<float>(v);
}
int integer_arg(const json &a, const char *key, int fallback, int lo, int hi)
{
	if (!mcp::args::has(a, key)) return fallback;
	double v = mcp::args::num(a, key);
	if (!std::isfinite(v) || std::trunc(v) != v)
		throw ToolError(std::format("argument '{}' must be an integer", key));
	if (v < lo || v > hi)
		throw ToolError(std::format("argument '{}' must be between {} and {}", key, lo, hi));
	return static_cast<int>(v);
}
Vec3 vector_arg(const json &a, const char *key)
{
	auto v = mcp::args::vec3(a, key);
	if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
		throw ToolError(std::format("argument '{}' must contain finite coordinates", key));
	return {v.x, v.y, v.z};
}
void check_point(Vec3 p)
{
	if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
	    std::max({std::abs(p.x), std::abs(p.y), std::abs(p.z)}) > 32768)
		throw ToolError("brush coordinates must be finite and within Hammer's -32768..32768 world limits");
}
int axis_arg(const json &a)
{
	std::string axis = mcp::args::str_or(a, "axis", "z");
	if (axis == "x") return 0;
	if (axis == "y") return 1;
	if (axis == "z") return 2;
	throw ToolError("argument 'axis' must be x, y or z");
}
struct Bounds { Vec3 mins, maxs; };
Bounds bounds_arg(const json &a)
{
	bool extents = mcp::args::has(a, "mins") || mcp::args::has(a, "maxs");
	bool centered = mcp::args::has(a, "center") || mcp::args::has(a, "size");
	bool nested = mcp::args::has(a, "bounds");
	if (static_cast<int>(extents) + static_cast<int>(centered) + static_cast<int>(nested) != 1)
		throw ToolError("provide exactly one bounds form: mins/maxs, center/size, or bounds:{mins,maxs}");
	Bounds b;
	if (nested)
	{
		if (!a.at("bounds").is_object()) throw ToolError("argument 'bounds' must be {mins,maxs}");
		b = {vector_arg(a.at("bounds"), "mins"), vector_arg(a.at("bounds"), "maxs")};
	}
	else if (extents) b = {vector_arg(a, "mins"), vector_arg(a, "maxs")};
	else
	{
		Vec3 center = vector_arg(a, "center"), size = vector_arg(a, "size");
		if (size.x <= 0 || size.y <= 0 || size.z <= 0) throw ToolError("size must be positive on every axis");
		b = {sub(center, mul(size, 0.5f)), add(center, mul(size, 0.5f))};
	}
	check_point(b.mins);
	check_point(b.maxs);
	if (b.mins.x >= b.maxs.x || b.mins.y >= b.maxs.y || b.mins.z >= b.maxs.z)
		throw ToolError("each mins coordinate must be strictly less than maxs");
	return b;
}

brush::Plane plane_arg(const json &a)
{
	bool points = mcp::args::has(a, "points");
	if (points == (mcp::args::has(a, "normal") || mcp::args::has(a, "dist")))
		throw ToolError("a plane needs either points:[a,b,c] or normal:[x,y,z] and dist");
	if (points)
	{
		const json &p = a.at("points");
		if (!p.is_array() || p.size() != 3) throw ToolError("plane points must contain exactly three vectors in VMF winding order");
		Vec3 v[3];
		for (int i = 0; i < 3; ++i)
		{
			v[i] = vector_arg(json{{"point", p[i]}}, "point");
			check_point(v[i]);
		}
		Vec3 u = sub(v[0], v[1]), w = sub(v[2], v[1]);
		Vec3 cross{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
		if (dot(cross, cross) < 1e-10f) throw ToolError("plane points must not be collinear");
		return brush::plane_from_points(v[0], v[1], v[2]);
	}
	Vec3 normal = vector_arg(a, "normal");
	float length = std::sqrt(dot(normal, normal));
	if (!std::isfinite(length) || length < 1e-6f) throw ToolError("plane normal must have nonzero length");
	if (!mcp::args::has(a, "dist")) throw ToolError("normal-form planes require 'dist'");
	return {mul(normal, 1.0f / length), number_arg(a, "dist", 0) / length};
}
brush::FaceUV uv_arg(const json &a)
{
	if (!a.is_object()) throw ToolError("face uv must be an object");
	brush::FaceUV uv;
	for (const char *key : {"uaxis", "vaxis"})
	{
		if (!mcp::args::has(a, key)) continue;
		const json &v = a.at(key);
		if (!v.is_array() || v.size() != 4) throw ToolError(std::format("uv '{}' must be [x,y,z,shift]", key));
		auto &out = std::string(key) == "uaxis" ? uv.uaxis : uv.vaxis;
		for (int i = 0; i < 4; ++i) out[i] = number_arg(json{{"value", v[i]}}, "value", 0);
		if (out[0] * out[0] + out[1] * out[1] + out[2] * out[2] < 1e-10f)
			throw ToolError("texture axis directions must be nonzero");
	}
	if (mcp::args::has(a, "scale"))
	{
		const json &v = a.at("scale");
		if (!v.is_array() || v.size() != 2) throw ToolError("uv scale must be [u,v]");
		for (int i = 0; i < 2; ++i)
		{
			uv.scale[i] = number_arg(json{{"value", v[i]}}, "value", 0);
			if (std::abs(uv.scale[i]) < 1e-6f) throw ToolError("texture scales must be nonzero");
		}
	}
	uv.rotation = number_arg(a, "rotation", 0);
	uv.lightmap_scale = integer_arg(a, "lightmap_scale", 0, 1, 1024);
	return uv;
}

std::vector<MapSolid *> collect_solids(MapDoc *d, const json &a, const char *key, bool fallback)
{
	std::vector<MapClass *> roots;
	if (mcp::args::has(a, key))
		for (int id : mcp::args::ids(a, key)) roots.push_back(obj::require_by_id(d, id));
	else if (fallback) roots = sel::objects(d);
	else throw ToolError(std::format("provide explicit '{}'", key));
	std::set<MapSolid *> seen;
	std::vector<MapSolid *> out;
	for (MapClass *o : roots)
	{
		if (obj::kind(o) == ObjKind::World) throw ToolError("pass solid, group or brush-entity ids, not the world id");
		auto solids = brush::solids_in(o);
		if (solids.empty()) throw ToolError(std::format("object {} contains no solids", obj::id(o)));
		for (MapSolid *s : solids) if (seen.insert(s).second) out.push_back(s);
	}
	if (out.empty()) throw ToolError(std::format("no solids: pass '{}' or select solid-containing objects", key));
	return out;
}
MapSolid *require_solid(MapDoc *d, int id)
{
	MapSolid *s = solid::cast(obj::require_by_id(d, id));
	if (!s) throw ToolError(std::format("object {} is not a solid", id));
	return s;
}
MapSolid *require_solid(MapDoc *d, const json &a)
{
	if (!mcp::args::has(a, "id")) throw ToolError("provide an explicit solid 'id'");
	return require_solid(d, integer_arg(a, "id", 0, 1, std::numeric_limits<int>::max()));
}

json result_objects(const std::vector<MapClass *> &roots)
{
	json ids = json::array(), groups = json::array(), top = json::array();
	std::set<MapClass *> seen;
	for (MapClass *o : roots)
	{
		top.push_back(obj::id(o));
		auto visit = [&](MapClass *c) {
			if (seen.insert(c).second)
			{
				if (obj::kind(c) == ObjKind::Solid) ids.push_back(obj::id(c));
				else if (obj::kind(c) == ObjKind::Group) groups.push_back(obj::id(c));
			}
			return true;
		};
		visit(o);
		obj::for_each_descendant(o, visit);
	}
	return {{"ids", ids}, {"count", ids.size()}, {"group_ids", groups}, {"top_level_ids", top}};
}
json solid_result(const std::vector<MapSolid *> &solids)
{
	std::vector<MapClass *> objects;
	for (MapSolid *s : solids) objects.push_back(s);
	return result_objects(objects);
}
void finish(MapDoc *d, const std::vector<MapClass *> &objects)
{
	for (MapClass *o : objects) doc::update_object(d, o);
	doc::set_modified(d);
	doc::update_all_views(d, MAPVIEW_UPDATE_OBJECTS | MAPVIEW_UPDATE_SELECTION);
}
void check_geometry(MapClass *o)
{
	if (!o) throw ToolError("Hammer could not create the requested geometry");
	const auto solids = brush::solids_in(o);
	if (solids.empty()) throw ToolError("the requested geometry produced no solid segments");
	for (MapSolid *s : solids)
	{
		if (!brush::valid(s) || solid::face_count(s) < 4 || !(brush::volume(s) > 1e-6))
			throw ToolError("the requested geometry does not form a closed, nondegenerate solid");
		Vec3 mins, maxs;
		brush::bounds(s, mins, maxs);
		check_point(mins);
		check_point(maxs);
	}
}
void prepare_for_world(MapClass *root)
{
	// Native Split/Subtract mark detached pieces temporary; KeepNew ignores them
	// until this flag is cleared, including children below a replacement group.
	root->SetTemporary(false);
	obj::for_each_descendant(root, [](MapClass *child) {
		child->SetTemporary(false);
		return true;
	});
}
json add_created(MapDoc *d, Owned created, const char *undoName)
{
	check_geometry(created.get());
	Undo undo(d, undoName);
	MapClass *o = created.get();
	prepare_for_world(o);
	doc::add_object(d, o);
	created.release();
	undo.keep_new(o);
	sel::set(d, {o});
	finish(d, {o});
	return result_objects({o});
}
Owned group_pieces(std::vector<Owned> pieces)
{
	if (pieces.empty()) return {};
	if (pieces.size() == 1) return std::move(pieces.front());
	Owned group(obj::create_group());
	for (Owned &piece : pieces)
	{
		group->AddChild(piece.get());
		piece.release();
	}
	obj::calc_bounds(group.get());
	return group;
}
std::vector<Owned> subtract_pieces(std::vector<Owned> from, MapClass *carver, bool &intersected)
{
	std::vector<Owned> out;
	for (Owned &piece : from)
	{
		std::vector<MapSolid *> outside;
		bool hit = brush::subtract(solid_of(piece), carver, outside);
		for (MapSolid *s : outside) out.push_back(own(s));
		if (hit) intersected = true;
		else out.push_back(std::move(piece));
	}
	return out;
}
struct Replacement
{
	MapSolid *original;
	MapClass *parent;
	Owned created;
};
json replace_objects(MapDoc *d, std::vector<Replacement> &changes, const char *undoName, bool clipped = false)
{
	if (changes.empty()) return result_objects({});
	for (const auto &r : changes) if (r.created) check_geometry(r.created.get());
	Undo undo(d, undoName);
	std::vector<MapClass *> originals, created;
	json removed = json::array();
	for (const auto &r : changes)
	{
		undo.keep(r.original);
		originals.push_back(r.original);
		removed.push_back(obj::id(r.original));
	}
	// Inserting every replacement first prevents DeleteObject from destroying an emptied parent.
	for (auto &r : changes)
		if (r.created)
		{
			MapClass *o = r.created.get();
			prepare_for_world(o);
			doc::add_object(d, o, r.parent);
			r.created.release();
			undo.keep_new(o);
			created.push_back(o);
		}
	if (clipped) for (MapClass *o : originals) obj::post_update(o, Notify_Clipped);
	doc::delete_objects(d, originals, false);
	sel::set(d, created);
	finish(d, created);
	json out = result_objects(created);
	out["removed_ids"] = removed;
	return out;
}

json info(MapSolid *s, bool full)
{
	brush::Topology topology = brush::topology(s);
	Vec3 mins, maxs;
	brush::bounds(s, mins, maxs);
	json out = {{"id", obj::id(s)}, {"valid", brush::valid(s)},
	            {"bounds", {{"mins", vector_json(mins)}, {"maxs", vector_json(maxs)}}},
	            {"volume", brush::volume(s)}, {"vertex_count", topology.vertices.size()},
	            {"edge_count", topology.edges.size()}, {"face_count", topology.faces.size()}};
	if (!full) return out;
	json vertices = json::array(), edges = json::array(), faces = json::array();
	for (Vec3 v : topology.vertices) vertices.push_back(vector_json(v));
	for (auto edge : topology.edges) edges.push_back(json::array({edge[0], edge[1]}));
	for (int i = 0; i < solid::face_count(s); ++i)
	{
		MapFace *f = solid::face(s, i);
		Vec3 normal;
		float dist;
		face::plane(f, normal, dist);
		auto texture = face::tex(f);
		json points = json::array();
		for (Vec3 p : face::points(f)) points.push_back(vector_json(p));
		faces.push_back({{"index", i}, {"id", face::id(f)}, {"vertices", topology.faces.at(i)}, {"points", points},
		                 {"plane", {{"normal", vector_json(normal)}, {"dist", dist}}}, {"material", texture.material},
		                 {"uaxis", json::array({texture.uaxis[0], texture.uaxis[1], texture.uaxis[2], texture.uaxis[3]})},
		                 {"vaxis", json::array({texture.vaxis[0], texture.vaxis[1], texture.vaxis[2], texture.vaxis[3]})},
		                 {"scale", json::array({texture.scale[0], texture.scale[1]})}, {"rotation", texture.rotation},
		                 {"lightmap_scale", texture.lightmap_scale}, {"smoothing_groups", texture.smoothing_groups},
		                 {"displacement", face::has_displacement(f)}});
	}
	out["vertices"] = std::move(vertices);
	out["edges"] = std::move(edges);
	out["faces"] = std::move(faces);
	return out;
}

brush::FaceSpec hull_face(const brush::Plane &p, const std::vector<MapSolid *> &sources)
{
	brush::FaceSpec spec;
	spec.plane = p;
	for (MapSolid *s : sources)
		for (int i = 0; i < solid::face_count(s); ++i)
		{
			MapFace *f = solid::face(s, i);
			Vec3 normal;
			float dist;
			face::plane(f, normal, dist);
			if (dot(p.normal, normal) < 0.9999f || std::abs(p.dist - dist) > 0.02f) continue;
			auto t = face::tex(f);
			spec.material = t.material;
			brush::FaceUV uv;
			std::copy_n(t.uaxis, 4, uv.uaxis.begin());
			std::copy_n(t.vaxis, 4, uv.vaxis.begin());
			std::copy_n(t.scale, 2, uv.scale.begin());
			uv.rotation = t.rotation;
			uv.lightmap_scale = t.lightmap_scale;
			spec.uv = uv;
			return spec;
		}
	return spec;
}
Bounds combined_bounds(const std::vector<MapSolid *> &solids)
{
	Bounds out;
	brush::bounds(solids.front(), out.mins, out.maxs);
	for (size_t i = 1; i < solids.size(); ++i)
	{
		Vec3 lo, hi;
		brush::bounds(solids[i], lo, hi);
		out.mins = {std::min(out.mins.x, lo.x), std::min(out.mins.y, lo.y), std::min(out.mins.z, lo.z)};
		out.maxs = {std::max(out.maxs.x, hi.x), std::max(out.maxs.y, hi.y), std::max(out.maxs.z, hi.z)};
	}
	return out;
}
Vec3 pivot_arg(const json &a, const std::vector<MapSolid *> &solids)
{
	if (mcp::args::has(a, "pivot")) return vector_arg(a, "pivot");
	auto b = combined_bounds(solids);
	return mul(add(b.mins, b.maxs), 0.5f);
}
void validate_transform(const std::vector<MapSolid *> &solids, Vec3 pivot, Vec3 scale, Vec3 delta = {})
{
	for (MapSolid *s : solids)
		for (Vec3 p : brush::topology(s).vertices)
		{
			Vec3 q = sub(p, pivot);
			check_point(add(add(pivot, {q.x * scale.x, q.y * scale.y, q.z * scale.z}), delta));
		}
}

brush::FaceFilter filter_arg(const json &value)
{
	if (value.is_string()) return brush::face_filter(value.get<std::string>());
	if (!value.is_object()) throw ToolError("face_filter must be a direction keyword or {normal,min_dot}");
	Vec3 normal = vector_arg(value, "normal");
	double size = std::hypot(static_cast<double>(normal.x), static_cast<double>(normal.y), static_cast<double>(normal.z));
	if (size < 1e-6f) throw ToolError("face_filter normal must be nonzero");
	float threshold = number_arg(value, "min_dot", 0.9f);
	if (threshold < -1 || threshold > 1) throw ToolError("face_filter min_dot must be between -1 and 1");
	return {mul(normal, static_cast<float>(1 / size)), threshold, false};
}
void apply_face_materials(MapClass *root, const json &a)
{
	std::optional<brush::FaceFilter> filter;
	if (a.contains("face_filter")) filter = filter_arg(a.at("face_filter"));
	if (!a.contains("face_materials")) return;
	const json &materials = a.at("face_materials");
	if (!materials.is_object()) throw ToolError("face_materials must map direction keywords to material names");
	std::vector<std::pair<brush::FaceFilter, std::string>> overrides;
	// Broad categories precede signed axes, so a specific direction wins.
	for (const char *key : {"sides", "top", "bottom", "+x", "-x", "+y", "-y", "+z", "-z"})
		if (materials.contains(key)) overrides.emplace_back(brush::face_filter(key), mcp::args::str(materials, key));
	for (auto it = materials.begin(); it != materials.end(); ++it) brush::face_filter(it.key());
	for (MapSolid *s : brush::solids_in(root))
		for (int i = 0; i < solid::face_count(s); ++i)
		{
			MapFace *f = solid::face(s, i);
			Vec3 normal;
			float distance;
			face::plane(f, normal, distance);
			if (filter && !filter->matches(normal)) continue;
			for (const auto &[direction, material] : overrides)
				if (direction.matches(normal)) brush::set_face_material(f, material);
		}
}
bool axis_aligned_box(MapSolid *s)
{
	if (solid::face_count(s) != 6) return false;
	for (int i = 0; i < 6; ++i)
	{
		Vec3 n;
		float distance;
		face::plane(solid::face(s, i), n, distance);
		const int offAxis = (std::abs(n.x) < 0.00001f) + (std::abs(n.y) < 0.00001f) + (std::abs(n.z) < 0.00001f);
		if (offAxis != 2) return false;
	}
	return true;
}
void clip_wall_interval(std::vector<Vec3> &polygon, Vec3 start, Vec3 direction, float distance, bool keepAfter)
{
	std::vector<Vec3> clipped;
	clipped.reserve(polygon.size() + 1);
	for (size_t i = 0; i < polygon.size(); ++i)
	{
		const Vec3 a = polygon[i], b = polygon[(i + 1) % polygon.size()];
		const float sign = keepAfter ? -1.0f : 1.0f;
		const float da = sign * (dot(direction, sub(a, start)) - distance);
		const float db = sign * (dot(direction, sub(b, start)) - distance);
		if (da <= 0) clipped.push_back(a);
		if ((da <= 0) != (db <= 0))
		{
			const float fraction = da / (da - db);
			if (fraction > 0 && fraction < 1)
				clipped.push_back(add(a, mul(sub(b, a), fraction)));
		}
	}
	polygon = std::move(clipped);
}
Owned convex_points(const std::vector<Vec3> &points, const std::string &material, const std::string &verticalMaterial = "")
{
	std::string error;
	const auto planes = brush::convex_hull_planes(points, error);
	if (planes.empty()) throw ToolError(error);
	std::vector<brush::FaceSpec> faces;
	for (const auto &plane : planes)
	{
		brush::FaceSpec spec;
		Vec3 center{};
		for (Vec3 p : points)
			if (std::abs(brush::plane_distance(plane, p)) < 0.01f)
			{
				spec.points.push_back(p);
				center = add(center, p);
			}
		center = mul(center, 1.0f / static_cast<float>(spec.points.size()));
		const Vec3 u = sub(spec.points.front(), center);
		const Vec3 n = plane.normal;
		const Vec3 v{n.y * u.z - n.z * u.y, n.z * u.x - n.x * u.z, n.x * u.y - n.y * u.x};
		std::sort(spec.points.begin(), spec.points.end(), [&](Vec3 a, Vec3 b) {
			a = sub(a, center); b = sub(b, center);
			return std::atan2(dot(a, v), dot(a, u)) > std::atan2(dot(b, v), dot(b, u));
		});
		if (std::abs(n.z) < 0.001f) spec.material = verticalMaterial;
		faces.push_back(std::move(spec));
	}
	Owned result = own(brush::create_from_windings(faces, material, error));
	if (!result) throw ToolError(error);
	return result;
}
json add_pieces(MapDoc *d, std::vector<Owned> pieces, const char *name, const json &a)
{
	if (pieces.empty()) throw ToolError("the requested geometry contains no solid segments");
	for (const auto &piece : pieces) apply_face_materials(piece.get(), a);
	return add_created(d, group_pieces(std::move(pieces)), name);
}
json face_filter_schema()
{
	using namespace mcp::schema;
	return {{"description", "Normalized outward dot>=.9; sides abs(z)<=.1."},
	        {"oneOf", json::array({
	            enumeration({"top", "bottom", "sides", "+x", "-x", "+y", "-y", "+z", "-z"}, ""),
	            object({{"normal", vec3("")},
	                    {"min_dot", number("")}}, {"normal"})})}};
}
void material_schema(json &schema)
{
	using namespace mcp::schema;
	json properties = json::object();
	for (const char *key : {"top", "bottom", "sides", "+x", "-x", "+y", "-y", "+z", "-z"})
		properties[key] = string("");
	schema["properties"]["face_materials"] = object({});
	schema["properties"]["face_materials"]["properties"] = std::move(properties);
	schema["properties"]["face_materials"]["description"] = "Axes win; rest unchanged.";
	schema["properties"]["face_filter"] = face_filter_schema();
}

json bounds_schema()
{
	return mcp::schema::object({{"mins", mcp::schema::vec3("")},
	                            {"maxs", mcp::schema::vec3("")}}, {"mins", "maxs"});
}
json plane_schema(bool texture)
{
	json out = mcp::schema::object({
	    {"points", mcp::schema::array(mcp::schema::vec3(""), "")},
	    {"normal", mcp::schema::vec3("")},
	    {"dist", mcp::schema::number("")}});
	out["description"] = "VMF-wound world XYZ or outward normal/dist; inside dot(normal,p)<=dist; normalize both.";
	if (texture)
	{
		out["properties"]["material"] = mcp::schema::string("Default material.");
		json uv = mcp::schema::object({
		    {"uaxis", {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 4}, {"maxItems", 4}, {"description", "[x,y,z,shift]; default [1,0,0,0]."}}},
		    {"vaxis", {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 4}, {"maxItems", 4}, {"description", "[x,y,z,shift]; default [0,-1,0,0]."}}},
		    {"scale", mcp::schema::vec2("U/V world units/texel; default [.25,.25].")},
		    {"rotation", mcp::schema::number("Informational degrees.")},
		    {"lightmap_scale", mcp::schema::integer("Luxel scale.")}});
		uv["description"] = "Default Hammer axes.";
		out["properties"]["uv"] = std::move(uv);
	}
	out["oneOf"] = json::array({json{{"required", {"points"}}}, json{{"required", {"normal", "dist"}}}});
	return out;
}
void register_brush_tools()
{
	using namespace mcp::schema;
	const char *materialDesc = "Default: current.";
	const char *idsDesc = "Solid/group/brush-entity; default selection.";
	const char *explicitDesc = "Solid/group/brush-entity ids.";
	auto creation = object({{"mins", vec3("")},
	                        {"maxs", vec3("")},
	                        {"center", vec3("")},
	                        {"size", vec3("")},
	                        {"bounds", bounds_schema()}, {"material", string(materialDesc)}});
	creation["properties"]["bounds"]["description"] = "World-unit XYZ: mins/maxs, center/size or bounds:{mins,maxs}.";
	creation["oneOf"] = json::array({json{{"required", {"mins", "maxs"}}},
	                                      json{{"required", {"center", "size"}}}, json{{"required", {"bounds"}}}});
	material_schema(creation);

	mcp::Tool t;
	t.name = "brush_create_box";
	t.description = "Axis-aligned box.";
	t.input_schema = creation;
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto b = bounds_arg(a);
		Owned solid = own(brush::create_box(b.mins, b.maxs, mcp::args::str_or(a, "material", "")));
		apply_face_materials(solid.get(), a);
		return mcp::Result().json(add_created(d, std::move(solid), "Create Box"));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_primitive";
	t.description = "Arch/torus grouped; x/y swap extents then rotate Z primitive.";
	t.input_schema = creation;
	auto &p = t.input_schema["properties"];
	p["type"] = enumeration({"block", "wedge", "cylinder", "spike", "sphere", "arch", "torus"}, "");
	p["axis"] = enumeration({"x", "y", "z"}, "Longitudinal; arch/torus perpendicular; default z.");
	p["sides"] = integer("Default 8 (torus tube 16).");
	p["start_angle"] = number("Arch/torus tube degrees.");
	p["arc"] = number("Arch/torus tube degrees; default 180/360.");
	p["wall_width"] = integer("World units; default 32.");
	p["add_height"] = integer("World-unit rise: arch/segment, torus total.");
	p["cross_section_radius"] = number("World units; default min radial extent/4.");
	p["rotation_start_angle"] = number("Torus major-ring degrees.");
	p["rotation_sides"] = integer("Torus major ring.");
	p["rotation_arc"] = number("Torus major-ring degrees; default 360.");
	t.input_schema["required"] = json::array({"type"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto b = bounds_arg(a);
		std::string type = mcp::args::str(a, "type"), material = mcp::args::str_or(a, "material", "");
		int axis = axis_arg(a);
		Vec3 center = mul(add(b.mins, b.maxs), 0.5f), half = mul(sub(b.maxs, b.mins), 0.5f);
		if (axis == 0) std::swap(half.x, half.z);
		if (axis == 1) std::swap(half.y, half.z);
		b = {sub(center, half), add(center, half)};
		int sides = integer_arg(a, "sides", type == "torus" ? 16 : 8, type == "arch" ? 1 : 3,
		                        type == "sphere" ? 22 : (type == "arch" || type == "torus") ? 128 : 32);
		Owned created;
		if (type == "arch" || type == "torus")
		{
			float arc = number_arg(a, "arc", type == "arch" ? 180.0f : 360.0f);
			float angle = number_arg(a, "start_angle", 0);
			int wall = integer_arg(a, "wall_width", 32, 1, 32768), height = integer_arg(a, "add_height", 0, -32768, 32768);
			if (arc <= 0 || arc > 360) throw ToolError("arc must be >0 and <=360 degrees");
			if (wall >= std::min(half.x, half.y)) throw ToolError("wall_width must be smaller than half the smaller radial extent");
			if (type == "arch") created.reset(brush::create_arch(b.mins, b.maxs, angle, sides, arc, wall, height, material));
			else
			{
				float radius = number_arg(a, "cross_section_radius", std::min(half.x, half.y) * 0.5f);
				float rotArc = number_arg(a, "rotation_arc", 360), rotAngle = number_arg(a, "rotation_start_angle", 0);
				int rotSides = integer_arg(a, "rotation_sides", 16, 3, 32);
				if (radius <= 0 || radius > std::min(half.x, half.y) * 0.5f)
					throw ToolError("cross_section_radius must be positive and no larger than one quarter of the smaller radial extent");
				if (rotArc <= 0 || rotArc > 360) throw ToolError("rotation_arc must be >0 and <=360 degrees");
				created.reset(brush::create_torus(b.mins, b.maxs, angle, sides, arc, wall, radius, rotAngle, rotSides, rotArc, height, material));
			}
		}
		else
		{
			brush::Primitive primitive;
			if (type == "block") primitive = brush::Primitive::Block;
			else if (type == "wedge") primitive = brush::Primitive::Wedge;
			else if (type == "cylinder") primitive = brush::Primitive::Cylinder;
			else if (type == "spike") primitive = brush::Primitive::Spike;
			else if (type == "sphere") primitive = brush::Primitive::Sphere;
			else throw ToolError("type must be block, wedge, cylinder, spike, sphere, arch or torus");
			created = own(brush::create_primitive(primitive, b.mins, b.maxs, sides, material));
		}
		if (!created) throw ToolError("Hammer could not create the requested primitive");
		if (axis == 0) brush::trans_rotate(created.get(), center, 0, 90, 0);
		if (axis == 1) brush::trans_rotate(created.get(), center, -90, 0, 0);
		apply_face_materials(created.get(), a);
		return mcp::Result().json(add_created(d, std::move(created), "Create Primitive"));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_from_planes";
	t.description = "Convex solid.";
	t.input_schema = object({{"planes", array(plane_schema(true), "")},
	                         {"material", string(materialDesc)}}, {"planes"});
	material_schema(t.input_schema);
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		if (!a.contains("planes") || !a.at("planes").is_array() || a.at("planes").size() < 4 || a.at("planes").size() > 512)
			throw ToolError("planes must contain 4..512 face specifications");
		std::vector<brush::FaceSpec> specs;
		for (const auto &entry : a.at("planes"))
		{
			brush::FaceSpec spec;
			spec.plane = plane_arg(entry);
			spec.material = mcp::args::str_or(entry, "material", "");
			if (mcp::args::has(entry, "uv")) spec.uv = uv_arg(entry.at("uv"));
			specs.push_back(std::move(spec));
		}
		std::string error;
		std::vector<int> unused;
		Owned created = own(brush::create_from_planes(specs, mcp::args::str_or(a, "material", ""), error, &unused));
		if (!created) throw ToolError(error);
		apply_face_materials(created.get(), a);
		json out = add_created(d, std::move(created), "Create Brush From Planes");
		out["unused_planes"] = unused;
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_from_points";
	t.description = "Convex hull.";
	t.input_schema = object({{"points", array(vec3(""), ">=4 world XYZ.")},
	                         {"material", string(materialDesc)}}, {"points"});
	material_schema(t.input_schema);
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		if (!a.contains("points") || !a.at("points").is_array() || a.at("points").size() < 4)
			throw ToolError("points must contain at least four 3D points");
		std::vector<Vec3> points;
		for (const json &v : a.at("points"))
		{
			Vec3 p = vector_arg(json{{"point", v}}, "point");
			check_point(p);
			points.push_back(p);
		}
		std::string error;
		auto planes = brush::convex_hull_planes(points, error);
		if (planes.empty()) throw ToolError(error);
		std::vector<brush::FaceSpec> specs;
		for (auto plane : planes) { brush::FaceSpec s; s.plane = plane; specs.push_back(std::move(s)); }
		Owned created = own(brush::create_from_planes(specs, mcp::args::str_or(a, "material", ""), error));
		if (!created) throw ToolError(error);
		apply_face_materials(created.get(), a);
		return mcp::Result().json(add_created(d, std::move(created), "Create Convex Hull"));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_roof";
	t.description = "Convex roofs.";
	t.input_schema = object({
	    {"mins", vec3("World XY; Z=eave/base.")},
	    {"maxs", vec3("XY; Z ignored.")},
	    {"ridge_height", number("Rise above mins.z; flat thickness.")},
	    {"ridge_axis", enumeration({"x", "y"}, "Shed rises on perpendicular +axis; default x.")},
	    {"style", enumeration({"gable", "hip", "shed", "flat"}, "Default gable.")},
	    {"overhang", number("")},
	    {"material", string(materialDesc)}, {"gable_material", string("Vertical; default material.")}},
	    {"mins", "maxs", "ridge_height"});
	material_schema(t.input_schema);
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		Vec3 lo = vector_arg(a, "mins"), hi = vector_arg(a, "maxs");
		float rise = number_arg(a, "ridge_height", 0), overhang = number_arg(a, "overhang", 0);
		if (lo.x >= hi.x || lo.y >= hi.y || rise <= 0 || overhang < 0)
			throw ToolError("roof footprint must have positive XY size, ridge_height >0 and overhang >=0");
		lo.x -= overhang; lo.y -= overhang; hi.x += overhang; hi.y += overhang;
		hi.z = lo.z + rise;
		check_point(lo); check_point(hi);
		std::string style = mcp::args::str_or(a, "style", "gable");
		std::string axis = mcp::args::str_or(a, "ridge_axis", "x");
		if (axis != "x" && axis != "y") throw ToolError("ridge_axis must be x or y");
		std::vector<Vec3> points{{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}};
		float cx = (lo.x + hi.x) * 0.5f, cy = (lo.y + hi.y) * 0.5f;
		if (style == "flat")
			points.insert(points.end(), {{lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}});
		else if (style == "shed")
		{
			if (axis == "x") points.insert(points.end(), {{lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}});
			else points.insert(points.end(), {{hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}});
		}
		else if (style == "gable" || style == "hip")
		{
			float inset = style == "hip" ? std::min(hi.x - lo.x, hi.y - lo.y) * 0.5f : 0;
			if (axis == "x")
			{
				points.push_back({lo.x + inset, cy, hi.z});
				if (hi.x - lo.x - 2 * inset > 0.01f) points.push_back({hi.x - inset, cy, hi.z});
			}
			else
			{
				points.push_back({cx, lo.y + inset, hi.z});
				if (hi.y - lo.y - 2 * inset > 0.01f) points.push_back({cx, hi.y - inset, hi.z});
			}
		}
		else throw ToolError("style must be gable, hip, shed or flat");
		std::string material = mcp::args::str_or(a, "material", "");
		Owned roof = convex_points(points, material, mcp::args::str_or(a, "gable_material", material));
		apply_face_materials(roof.get(), a);
		return mcp::Result().json(add_created(d, std::move(roof), "Create Roof"));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_wall_path";
	t.description = "World-unit walls centered on XY path; mitered corners, square gap ends.";
	json gap = object({{"segment", integer("0-based.")},
	                   {"from", number("Distance from segment start.")},
	                   {"to", number(">from.")}}, {"segment", "from", "to"});
	t.input_schema = object({{"points", array(vec2(""), ">=2 world XY; >=3 if closed.")},
	                         {"closed", mcp::schema::boolean("Default false.")},
	                         {"z", number("Bottom.")}, {"height", number("")},
	                         {"thickness", number("")},
	                         {"material", string(materialDesc)}, {"gaps", array(gap, "Omitted intervals.")}},
	                        {"points", "z", "height", "thickness"});
	material_schema(t.input_schema);
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		bool closed = mcp::args::boolean_or(a, "closed", false);
		const auto &input = a.at("points");
		if (!input.is_array() || input.size() < (closed ? 3u : 2u)) throw ToolError("wall path needs at least two points (three when closed)");
		float z = number_arg(a, "z", 0), height = number_arg(a, "height", 0), thickness = number_arg(a, "thickness", 0);
		if (height <= 0 || thickness <= 0) throw ToolError("height and thickness must be positive");
		std::vector<Vec3> points;
		for (const auto &p : input)
		{
			if (!p.is_array() || p.size() != 2) throw ToolError("wall path points must be [x,y]");
			Vec3 v{number_arg(json{{"v", p[0]}}, "v", 0), number_arg(json{{"v", p[1]}}, "v", 0), z};
			check_point(v); points.push_back(v);
		}
		size_t count = points.size() - (closed ? 0 : 1);
		std::vector<Vec3> directions(count);
		std::vector<float> lengths(count);
		for (size_t i = 0; i < count; ++i)
		{
			const Vec3 delta = sub(points[(i + 1) % points.size()], points[i]);
			lengths[i] = std::sqrt(dot(delta, delta));
			if (lengths[i] < 0.01f) throw ToolError("consecutive wall path points must be distinct");
			directions[i] = mul(delta, 1 / lengths[i]);
		}
		std::vector<Vec3> joins(points.size());
		for (size_t i = 0; i < points.size(); ++i)
		{
			if (!closed && (i == 0 || i + 1 == points.size()))
			{
				const Vec3 direction = directions[i == 0 ? 0 : count - 1];
				joins[i] = {-direction.y * thickness * 0.5f, direction.x * thickness * 0.5f, 0};
				continue;
			}
			// Both adjoining segments share the same two offset-line intersections.
			// Their end face lies on the corner bisector, not on either square cap.
			const Vec3 bisector = add(directions[(i + count - 1) % count], directions[i % count]);
			const float square = dot(bisector, bisector);
			if (square < 1e-8f) throw ToolError("consecutive wall path segments must not reverse direction");
			joins[i] = mul(Vec3{-bisector.y, bisector.x, 0}, thickness / square);
		}
		std::vector<std::vector<std::pair<float, float>>> gaps(count);
		for (const auto &g : a.value("gaps", json::array()))
		{
			int segment = integer_arg(g, "segment", -1, 0, static_cast<int>(count) - 1);
			float from = number_arg(g, "from", -1), to = number_arg(g, "to", -1);
			if (segment < 0 || from < 0 || to <= from) throw ToolError("each gap needs segment, 0<=from<to within its segment");
			gaps[segment].emplace_back(from, to);
		}
		std::vector<Owned> pieces;
		std::string material = mcp::args::str_or(a, "material", "");
		for (size_t i = 0; i < count; ++i)
		{
			const size_t next = (i + 1) % points.size();
			const Vec3 start = points[i], direction = directions[i];
			const float length = lengths[i];
			std::sort(gaps[i].begin(), gaps[i].end());
			auto emit = [&](float from, float to) {
				if (to - from < 0.01f) return;
				std::vector<Vec3> base{add(start, joins[i]), sub(start, joins[i]),
				                       sub(points[next], joins[next]), add(points[next], joins[next])};
				// Gaps stay perpendicular to the segment, including cuts through a miter.
				if (from > 0) clip_wall_interval(base, start, direction, from, true);
				if (to < length) clip_wall_interval(base, start, direction, to, false);
				std::string error;
				Owned piece = own(brush::create_prism(base, height, material, error));
				if (!piece) throw ToolError(error);
				pieces.push_back(std::move(piece));
			};
			float cursor = 0;
			for (const auto &[from, to] : gaps[i])
			{
				if (to > length) throw ToolError("gap to exceeds its segment length");
				emit(cursor, from);
				cursor = std::max(cursor, to);
			}
			emit(cursor, length);
		}
		return mcp::Result().json(add_pieces(d, std::move(pieces), "Create Wall Path", a));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_create_stairs";
	t.description = "World-unit steps ascend direction.";
	t.input_schema = object({{"start", vec3("Leading-bottom-edge center.")},
	                         {"direction", enumeration({"+x", "-x", "+y", "-y"}, "")},
	                         {"width", number("Centered across ascent.")},
	                         {"step_count", integer("")},
	                         {"rise", number("")}, {"run", number("")},
	                         {"material", string(materialDesc)}}, {"start", "direction", "width", "step_count", "rise", "run"});
	material_schema(t.input_schema);
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		Vec3 start = vector_arg(a, "start");
		std::string direction = mcp::args::str(a, "direction");
		Vec3 forward = brush::face_filter(direction).normal;
		if (forward.z != 0 || direction == "sides" || direction == "top" || direction == "bottom")
			throw ToolError("stairs direction must be +x, -x, +y or -y");
		float width = number_arg(a, "width", 0), rise = number_arg(a, "rise", 0), run = number_arg(a, "run", 0);
		int count = integer_arg(a, "step_count", 0, 1, 512);
		if (width <= 0 || rise <= 0 || run <= 0 || count == 0) throw ToolError("width, rise, run and step_count must be positive");
		Vec3 side{-forward.y * width * 0.5f, forward.x * width * 0.5f, 0};
		std::vector<Owned> pieces;
		for (int i = 0; i < count; ++i)
		{
			Vec3 p = add(start, mul(forward, i * run)), q = add(start, mul(forward, (i + 1) * run));
			Vec3 a0 = add(p, side), a1 = sub(p, side), a2 = add(q, side), a3 = sub(q, side);
			Vec3 lo{std::min({a0.x, a1.x, a2.x, a3.x}), std::min({a0.y, a1.y, a2.y, a3.y}), start.z};
			Vec3 hi{std::max({a0.x, a1.x, a2.x, a3.x}), std::max({a0.y, a1.y, a2.y, a3.y}), start.z + (i + 1) * rise};
			check_point(lo); check_point(hi);
			pieces.push_back(own(brush::create_box(lo, hi, mcp::args::str_or(a, "material", ""))));
		}
		return mcp::Result().json(add_pieces(d, std::move(pieces), "Create Stairs", a));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_cut_box";
	t.description = "Openings cross only their wall's thinner XY axis.";
	json opening = object({{"wall", integer("Axis-aligned wall id.")},
	                       {"center", number("Along longer XY from wall min, world units.")},
	                       {"bottom", number("Above wall min Z.")},
	                       {"width", number("Along wall.")},
	                       {"height", number("")}}, {"wall", "center", "bottom", "width", "height"});
	t.input_schema = object({{"targets", ids(explicitDesc)},
	                         {"boxes", array(bounds_schema(), "World units.")},
	                         {"openings", array(opening, "Wall ids join targets.")}});
	t.input_schema["anyOf"] = json::array({json{{"required", {"targets", "boxes"}}}, json{{"required", {"openings"}}}});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		std::vector<MapSolid *> targets;
		if (a.contains("targets")) targets = collect_solids(d, a, "targets", false);
		std::vector<Owned> boxes;
		if (a.contains("boxes"))
		{
			if (!a.contains("targets")) throw ToolError("boxes require explicit targets");
			for (const auto &entry : a.at("boxes"))
			{
				auto b = bounds_arg(entry);
				boxes.push_back(own(brush::create_box(b.mins, b.maxs, "")));
			}
		}
		std::vector<std::pair<MapSolid *, Owned>> openings;
		for (const auto &entry : a.value("openings", json::array()))
		{
			MapSolid *wall = require_solid(d, json{{"id", entry.at("wall")}});
			if (!axis_aligned_box(wall)) throw ToolError("relative openings require axis-aligned box walls; use boxes for other shapes");
			if (std::find(targets.begin(), targets.end(), wall) == targets.end()) targets.push_back(wall);
			Vec3 lo, hi;
			brush::bounds(wall, lo, hi);
			float center = number_arg(entry, "center", 0), bottom = number_arg(entry, "bottom", 0);
			float width = number_arg(entry, "width", 0), height = number_arg(entry, "height", 0);
			if (width <= 0 || height <= 0) throw ToolError("opening width and height must be positive");
			if (hi.x - lo.x >= hi.y - lo.y)
			{
				hi.x = lo.x + center + width * 0.5f; lo.x += center - width * 0.5f;
			}
			else
			{
				hi.y = lo.y + center + width * 0.5f; lo.y += center - width * 0.5f;
			}
			hi.z = lo.z + bottom + height; lo.z += bottom;
			check_point(lo); check_point(hi);
			openings.emplace_back(wall, own(brush::create_box(lo, hi, "")));
		}
		if (targets.empty() || (boxes.empty() && openings.empty())) throw ToolError("provide nonempty targets+boxes or openings");
		std::vector<Replacement> changes;
		struct TargetResult { int id; std::vector<MapSolid *> pieces; };
		std::vector<TargetResult> perTarget;
		std::vector<MapSolid *> unchanged;
		for (MapSolid *s : targets)
		{
			std::vector<Owned> pieces;
			pieces.push_back(own(brush::copy_solid(s)));
			bool hit = false;
			for (const Owned &carver : boxes) pieces = subtract_pieces(std::move(pieces), carver.get(), hit);
			for (const auto &[wall, carver] : openings)
				if (wall == s) pieces = subtract_pieces(std::move(pieces), carver.get(), hit);
			TargetResult record{obj::id(s), {}};
			if (hit)
			{
				for (const Owned &piece : pieces) record.pieces.push_back(solid_of(piece));
				changes.push_back({s, obj::parent(s), group_pieces(std::move(pieces))});
			}
			else { unchanged.push_back(s); record.pieces.push_back(s); }
			perTarget.push_back(std::move(record));
		}
		json out = replace_objects(d, changes, "Cut Brush Openings");
		if (!out.contains("removed_ids")) out["removed_ids"] = json::array();
		out["unchanged_ids"] = solid_result(unchanged)["ids"];
		for (MapSolid *s : unchanged)
		{
			out["ids"].push_back(obj::id(s));
			out["top_level_ids"].push_back(obj::id(s));
		}
		out["count"] = out["ids"].size();
		out["targets"] = json::array();
		for (const auto &target : perTarget) out["targets"].push_back({{"id", target.id}, {"ids", solid_result(target.pieces)["ids"]}});
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_hollow";
	t.description = "Native scaled-copy hollow.";
	t.input_schema = object({{"ids", ids(idsDesc)}, {"thickness", number("World units; abs>=2; +inward, -outward.")}}, {"thickness"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", true);
		if (!mcp::args::has(a, "thickness")) throw ToolError("provide wall 'thickness'");
		float thickness = number_arg(a, "thickness", 0);
		if (std::abs(thickness) < 2) throw ToolError("absolute thickness must be at least 2 world units");
		std::vector<Replacement> changes;
		bool labelParts = std::all_of(solids.begin(), solids.end(), axis_aligned_box);
		std::vector<std::pair<const char *, MapSolid *>> labelled;
		for (MapSolid *s : solids)
		{
			Vec3 mins, maxs;
			brush::bounds(s, mins, maxs);
			Vec3 half = mul(sub(maxs, mins), 0.5f), center = mul(add(mins, maxs), 0.5f);
			if (thickness > 0 && thickness >= std::min({half.x, half.y, half.z}))
				throw ToolError(std::format("thickness consumes solid {}; use less than half its smallest extent", obj::id(s)));
			Vec3 scale{(half.x - thickness) / half.x, (half.y - thickness) / half.y, (half.z - thickness) / half.z};
			validate_transform({s}, center, scale);
			Owned scaled = own(brush::copy_solid(s));
			brush::trans_scale(scaled.get(), center, scale);
			std::vector<MapSolid *> raw;
			bool hit = thickness > 0 ? brush::subtract(s, scaled.get(), raw) : brush::subtract(solid_of(scaled), s, raw);
			std::vector<Owned> pieces;
			for (MapSolid *piece : raw) pieces.push_back(own(piece));
			if (!hit || pieces.empty()) throw ToolError("native hollow produced no walls; reduce the thickness or use a different solid");
			if (labelParts)
			{
				Bounds outer{mins, maxs};
				if (thickness < 0)
				{
					outer.mins = add(mins, {thickness, thickness, thickness});
					outer.maxs = sub(maxs, {thickness, thickness, thickness});
				}
				for (MapSolid *piece : raw)
				{
					Vec3 lo, hi;
					brush::bounds(piece, lo, hi);
					const float width = std::abs(thickness);
					const auto slab = [&](float low, float high, float boundary, bool positive) {
						return std::abs(high - low - width) < 0.03f &&
						       std::abs((positive ? high : low) - boundary) < 0.03f;
					};
					const char *label = nullptr;
					if (slab(lo.z, hi.z, outer.mins.z, false)) label = "floor";
					else if (slab(lo.z, hi.z, outer.maxs.z, true)) label = "ceiling";
					else if (slab(lo.y, hi.y, outer.maxs.y, true)) label = "north";
					else if (slab(lo.y, hi.y, outer.mins.y, false)) label = "south";
					else if (slab(lo.x, hi.x, outer.maxs.x, true)) label = "east";
					else if (slab(lo.x, hi.x, outer.mins.x, false)) label = "west";
					if (!label) throw ToolError("could not identify a hollow box wall side");
					labelled.emplace_back(label, piece);
				}
			}
			changes.push_back({s, obj::parent(s), group_pieces(std::move(pieces))});
		}
		json out = replace_objects(d, changes, "Hollow Brushes");
		if (labelParts)
		{
			json parts = {{"floor", json::array()}, {"ceiling", json::array()}, {"north", json::array()},
			              {"south", json::array()}, {"east", json::array()}, {"west", json::array()}};
			for (const auto &[label, piece] : labelled) parts[label].push_back(obj::id(piece));
			out["parts"] = std::move(parts);
		}
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_carve";
	t.description = "Subtract solid/group/brush-entity carvers; preserve them; targets exclude carvers.";
	t.input_schema = object({{"ids", ids("Carver ids; default selection.")},
	                         {"targets", ids("Default world solids minus carvers, NOT selection.")}});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto carvers = collect_solids(d, a, "ids", true);
		bool explicitTargets = mcp::args::has(a, "targets");
		auto targets = explicitTargets ? collect_solids(d, a, "targets", false) : brush::world_solids(d);
		std::set<MapSolid *> carverSet(carvers.begin(), carvers.end());
		std::vector<Replacement> changes;
		for (MapSolid *s : targets)
		{
			if (carverSet.contains(s))
			{
				if (explicitTargets) throw ToolError("targets must not include a carver solid");
				continue;
			}
			std::vector<Owned> pieces;
			pieces.push_back(own(brush::copy_solid(s)));
			bool hit = false;
			for (MapSolid *carver : carvers) pieces = subtract_pieces(std::move(pieces), carver, hit);
			if (hit) changes.push_back({s, obj::parent(s), group_pieces(std::move(pieces))});
		}
		json out = replace_objects(d, changes, "Carve Brushes");
		out["carver_ids"] = solid_result(carvers)["ids"];
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_clip";
	t.description = "Split solids.";
	t.input_schema = object({{"ids", ids(explicitDesc)}, {"plane", plane_schema(false)},
	                         {"keep", enumeration({"front", "back", "both"}, "Front dot(normal,p)>dist; back <=dist; default both.")}}, {"ids", "plane"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", false);
		if (!a.contains("plane")) throw ToolError("provide a clipping plane");
		auto plane = plane_arg(a.at("plane"));
		std::string keep = mcp::args::str_or(a, "keep", "both");
		if (keep != "front" && keep != "back" && keep != "both") throw ToolError("keep must be front, back or both");
		std::vector<Replacement> changes;
		std::vector<MapSolid *> fronts, backs, unchanged;
		for (MapSolid *s : solids)
		{
			MapSolid *front = nullptr, *back = nullptr;
			int splitResult = brush::split(s, plane, keep == "back" ? nullptr : &front, keep == "front" ? nullptr : &back);
			Owned frontOwner = own(front), backOwner = own(back);
			if (splitResult == 1)
			{
				// Split's retained-side copy was rebuilt from imprecise seed planes.
				// Keep the original geometry and let the detached copy be destroyed.
				if (front) fronts.push_back(s);
				if (back) backs.push_back(s);
				unchanged.push_back(s);
				continue;
			}
			std::vector<Owned> pieces;
			if (front) { pieces.push_back(std::move(frontOwner)); fronts.push_back(front); }
			if (back) { pieces.push_back(std::move(backOwner)); backs.push_back(back); }
			changes.push_back({s, obj::parent(s), group_pieces(std::move(pieces))});
		}
		json out = replace_objects(d, changes, "Clip Brushes", true);
		out["unchanged_ids"] = solid_result(unchanged)["ids"];
		for (MapSolid *s : unchanged)
		{
			out["ids"].push_back(obj::id(s));
			out["top_level_ids"].push_back(obj::id(s));
		}
		out["count"] = out["ids"].size();
		out["front_ids"] = solid_result(fronts)["ids"];
		out["back_ids"] = solid_result(backs)["ids"];
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_merge";
	t.description = "Hull; force bypasses union-volume check. Keep coplanar material/UV; new faces use first material.";
	t.input_schema = object({{"ids", ids(explicitDesc)}, {"force", mcp::schema::boolean("")}}, {"ids"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", false);
		if (solids.size() < 2) throw ToolError("merge needs at least two distinct solids");
		bool force = mcp::args::boolean_or(a, "force", false);
		std::vector<Vec3> points;
		for (MapSolid *s : solids)
		{
			auto vertices = brush::topology(s).vertices;
			points.insert(points.end(), vertices.begin(), vertices.end());
		}
		std::string error;
		auto planes = brush::convex_hull_planes(points, error);
		if (planes.empty()) throw ToolError(error);
		std::vector<brush::FaceSpec> specs;
		for (auto plane : planes) specs.push_back(hull_face(plane, solids));
		std::string material = face::tex(solid::face(solids.front(), 0)).material;
		Owned merged = own(brush::create_from_planes(specs, material, error));
		if (!merged) throw ToolError(error);
		check_geometry(merged.get());
		double hullVolume = brush::volume(solid_of(merged)), unionVolume = 0;
		for (size_t i = 0; i < solids.size(); ++i)
		{
			std::vector<Owned> remaining;
			remaining.push_back(own(brush::copy_solid(solids[i])));
			bool hit = false;
			for (size_t j = 0; j < i && !remaining.empty(); ++j)
				remaining = subtract_pieces(std::move(remaining), solids[j], hit);
			for (const auto &piece : remaining) unionVolume += brush::volume(solid_of(piece));
		}
		if (!force && hullVolume - unionVolume > std::max(0.01, hullVolume * 1e-5))
			throw ToolError(std::format("union is not convex (union volume {}, hull volume {}); use force=true to fill the hull", unionVolume, hullVolume));
		MapClass *parent = obj::parent(solids.front());
		for (MapSolid *s : solids) if (obj::parent(s) != parent) { parent = nullptr; break; }
		Undo undo(d, "Merge Brushes");
		std::vector<MapClass *> originals;
		json removed = json::array();
		for (MapSolid *s : solids) { undo.keep(s); originals.push_back(s); removed.push_back(obj::id(s)); }
		MapClass *created = merged.get();
		prepare_for_world(created);
		doc::add_object(d, created, parent);
		merged.release();
		undo.keep_new(created);
		doc::delete_objects(d, originals, false);
		sel::set(d, {created});
		finish(d, {created});
		json out = result_objects({created});
		out["removed_ids"] = removed;
		out["union_volume"] = unionVolume;
		out["hull_volume"] = hullVolume;
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_info";
	t.description = "id returns an object; ids a list. detail:'full' adds indexed topology, windings, planes/material/UV.";
	t.input_schema = object({{"id", integer("Solid id.")}, {"ids", ids("Solid ids.")},
	                         {"detail", enumeration({"summary", "full"}, "Default summary.")}});
	t.input_schema["oneOf"] = json::array({json{{"required", {"id"}}}, json{{"required", {"ids"}}}});
	t.read_only = true;
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		const bool full = mcp::args::str_or(a, "detail", "summary") == "full";
		if (a.contains("id")) return mcp::Result().json(info(require_solid(d, a), full));
		json out = json::array();
		for (int id : mcp::args::ids(a, "ids")) out.push_back(info(require_solid(d, id), full));
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_vertices_move";
	t.description = "Move vertices; no displacements.";
	json move = object({{"index", integer("Latest brush_info full index.")},
	                    {"to", vec3("World XYZ.")},
	                    {"delta", vec3("Relative world XYZ.")}}, {"index"});
	move["description"] = "";
	move["oneOf"] = json::array({json{{"required", {"to"}}}, json{{"required", {"delta"}}}});
	t.input_schema = object({{"id", integer("Solid id.")}, {"moves", array(move, "Unique indices.")},
	                         {"allow_merge", mcp::schema::boolean("Collapse coincident vertices/degenerate faces.")}}, {"id", "moves"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		MapSolid *s = require_solid(d, a);
		if (!a.contains("moves") || !a.at("moves").is_array() || a.at("moves").empty()) throw ToolError("moves must be a nonempty array");
		auto topology = brush::topology(s);
		std::set<int> seen;
		std::vector<brush::VertexMove> moves;
		for (const json &move : a.at("moves"))
		{
			if (!mcp::args::has(move, "index")) throw ToolError("each move needs a vertex index");
			int index = integer_arg(move, "index", -1, 0, static_cast<int>(topology.vertices.size()) - 1);
			if (!seen.insert(index).second) throw ToolError("each vertex index may occur only once in moves");
			if (mcp::args::has(move, "to") == mcp::args::has(move, "delta")) throw ToolError("each move needs exactly one of to or delta");
			Vec3 to = mcp::args::has(move, "to") ? vector_arg(move, "to") : add(topology.vertices[index], vector_arg(move, "delta"));
			check_point(to);
			moves.push_back({index, to});
		}
		bool allowMerge = mcp::args::boolean_or(a, "allow_merge", false);
		Owned preview = own(brush::copy_solid(s));
		std::string error;
		if (!brush::move_vertices(nullptr, solid_of(preview), moves, allowMerge, error)) throw ToolError(error);
		Undo undo(d, "Move Brush Vertices");
		undo.keep(s);
		if (!brush::move_vertices(d, s, moves, allowMerge, error)) throw ToolError(error);
		finish(d, {s});
		json out = solid_result({s});
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_snap_to_grid";
	t.description = "Snap combined bounds min to nearest grid; keep shape/spacing.";
	t.input_schema = object({{"ids", ids(idsDesc)}, {"spacing", number("World units; default document grid.")}});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", true);
		float spacing = number_arg(a, "spacing", static_cast<float>(doc::grid_spacing(d)));
		if (spacing <= 0) throw ToolError("spacing must be positive");
		auto b = combined_bounds(solids);
		Vec3 snapped{std::round(b.mins.x / spacing) * spacing, std::round(b.mins.y / spacing) * spacing, std::round(b.mins.z / spacing) * spacing};
		Vec3 delta = sub(snapped, b.mins);
		validate_transform(solids, {}, {1, 1, 1}, delta);
		Undo undo(d, "Snap Brushes To Grid");
		std::vector<MapClass *> changed;
		for (MapSolid *s : solids) undo.keep(s);
		for (MapSolid *s : solids) { brush::trans_move(s, delta); changed.push_back(s); }
		finish(d, changed);
		json out = result_objects(changed);
		out["delta"] = vector_json(delta);
		out["spacing"] = spacing;
		return mcp::Result().json(out);
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_mirror";
	t.description = "Mirror on axis-normal plane through pivot.";
	t.input_schema = object({{"ids", ids(idsDesc)}, {"axis", enumeration({"x", "y", "z"}, "Default z.")},
	                         {"pivot", vec3("World XYZ; default combined bounds center.")}});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", true);
		int axis = axis_arg(a);
		Vec3 scale{1, 1, 1}, pivot = pivot_arg(a, solids);
		if (axis == 0) scale.x = -1;
		if (axis == 1) scale.y = -1;
		if (axis == 2) scale.z = -1;
		validate_transform(solids, pivot, scale);
		Undo undo(d, "Mirror Brushes");
		std::vector<MapClass *> changed;
		for (MapSolid *s : solids) undo.keep(s);
		for (MapSolid *s : solids) { brush::trans_scale(s, pivot, scale); changed.push_back(s); }
		finish(d, changed);
		return mcp::Result().json(result_objects(changed));
	};
	mcp::register_tool(std::move(t));

	t = {};
	t.name = "brush_scale";
	t.description = "Scale about pivot.";
	json factor = {{"oneOf", json::array({number(""), vec3("")})},
	               {"description", "Nonzero scalar/XYZ; negatives mirror."}};
	t.input_schema = object({{"ids", ids(idsDesc)}, {"factor", factor}, {"pivot", vec3("World XYZ; default combined bounds center.")}}, {"factor"});
	t.handler = [](const json &a) {
		MapDoc *d = doc::require();
		auto solids = collect_solids(d, a, "ids", true);
		if (!mcp::args::has(a, "factor")) throw ToolError("provide a scale factor");
		Vec3 scale;
		if (a.at("factor").is_number()) { float f = number_arg(a, "factor", 1); scale = {f, f, f}; }
		else scale = vector_arg(a, "factor");
		if (std::abs(scale.x) < 1e-6f || std::abs(scale.y) < 1e-6f || std::abs(scale.z) < 1e-6f) throw ToolError("scale factors must be nonzero");
		Vec3 pivot = pivot_arg(a, solids);
		validate_transform(solids, pivot, scale);
		Undo undo(d, "Scale Brushes");
		std::vector<MapClass *> changed;
		for (MapSolid *s : solids) undo.keep(s);
		for (MapSolid *s : solids) { brush::trans_scale(s, pivot, scale); changed.push_back(s); }
		finish(d, changed);
		return mcp::Result().json(result_objects(changed));
	};
	mcp::register_tool(std::move(t));
}
} // namespace

HMCP_REGISTER_TOOLS(register_brush_tools)
