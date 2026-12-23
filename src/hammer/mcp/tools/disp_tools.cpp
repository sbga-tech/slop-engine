#include "mcp/prelude.h"

// Displacement tools: create/destroy, read/write vertex data, paint, heightmaps, noise, subdivide, sew.
//
// Faces are addressed by face id (VMF "side" id) or {solid: <solid id>, face: <index>}.
// Vertex grids are (2^power + 1)^2 entries in row order (index = row * width + col).
#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <string>
#include <vector>

#include "builddisp.h"
#include "mcp/displacements.h"
#include "mcp/tools.h"

using hm::MapDoc;
using hm::MapFace;
using hm::Vec3;
using hm::disp::MapDisp;
using mcp::json;
using mcp::ToolError;

namespace
{
// --- small vector helpers ----------------------------------------------------------------------
Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec3 a) { return std::sqrt(dot(a, a)); }
bool is_zero(const Vector &a) { return a.x == 0 && a.y == 0 && a.z == 0; }
template <class V> json v3(const V &v) { return json::array({v.x, v.y, v.z}); }

Vec3 face_normal(MapFace *f)
{
	Vec3 n;
	float d;
	hm::face::plane(f, n, d);
	return n;
}

// --- face references ---------------------------------------------------------------------------
const char *kFaceRefDesc = "face id (VMF side id) or {solid: <solid id>, face: <face index>}";
const char *kFaceRefSchemaDesc = "Side id or {solid:id,face:0-based index}";

MapFace *resolve_face(MapDoc *doc, const json &v)
{
	if (v.is_number_integer())
	{
		int id = v.get<int>();
		MapFace *f = hm::face::find_by_id(doc, id);
		if (!f)
			throw ToolError(std::format("no face with id {}", id));
		return f;
	}
	if (v.is_object() && v.contains("solid") && v.contains("face"))
	{
		int sid = mcp::args::integer(v, "solid");
		int idx = mcp::args::integer(v, "face");
		hm::MapSolid *s = hm::solid::cast(hm::obj::require_by_id(doc, sid));
		if (!s)
			throw ToolError(std::format("object {} is not a solid", sid));
		int n = hm::solid::face_count(s);
		if (idx < 0 || idx >= n)
			throw ToolError(std::format("solid {} has {} faces; face index {} is out of range", sid, n, idx));
		return hm::solid::face(s, idx);
	}
	throw ToolError(std::string("face reference must be a ") + kFaceRefDesc);
}

MapFace *face_arg(MapDoc *doc, const json &a, const char *key)
{
	if (!a.contains(key))
		throw ToolError(std::format("missing argument '{}' ({})", key, kFaceRefDesc));
	return resolve_face(doc, a[key]);
}

std::vector<MapFace *> faces_arg(MapDoc *doc, const json &a, const char *key)
{
	if (!a.contains(key) || !a[key].is_array() || a[key].empty())
		throw ToolError(std::format("'{}' must be a non-empty array of face references ({})", key, kFaceRefDesc));
	std::vector<MapFace *> out;
	for (const json &v : a[key])
	{
		MapFace *f = resolve_face(doc, v);
		if (std::find(out.begin(), out.end(), f) == out.end())
			out.push_back(f);
	}
	return out;
}

std::vector<MapFace *> disp_faces_arg(MapDoc *doc, const json &a, const char *key)
{
	std::vector<MapFace *> faces = faces_arg(doc, a, key);
	for (MapFace *f : faces)
		hm::disp::require(f);
	return faces;
}

json face_ref(MapFace *f)
{
	return {{"face_id", hm::face::id(f)}, {"solid", hm::obj::id(hm::face::owner(f))},
	        {"face", hm::face::index_in_owner(f)}};
}

json face_refs(const std::vector<MapFace *> &faces)
{
	json out = json::array();
	for (MapFace *f : faces)
		out.push_back(face_ref(f));
	return out;
}

// hm::Undo::keep for every distinct solid owning one of the faces. Must happen before fetching MapDisp*.
void keep_solids(hm::Undo &undo, const std::vector<MapFace *> &faces, bool displaced_only = false)
{
	std::set<hm::MapClass *> kept;
	for (MapFace *f : faces)
	{
		if (displaced_only && !f->HasDisp())
			continue;
		auto *s = hm::face::owner(f);
		if (kept.insert(s).second)
			undo.keep(s);
	}
}

void finish(MapDoc *doc)
{
	hm::doc::set_modified(doc);
	hm::doc::update_all_views(doc, MAPVIEW_UPDATE_OBJECTS);
}

json flags_json(int flags)
{
	return {{"no_physics_collide", (flags & CCoreDispInfo::SURF_NOPHYSICS_COLL) != 0},
	        {"no_hull_collide", (flags & CCoreDispInfo::SURF_NOHULL_COLL) != 0},
	        {"no_ray_collide", (flags & CCoreDispInfo::SURF_NORAY_COLL) != 0}};
}

json neighbors_json(MapDisp *d)
{
	hm::disp::Handle h[4];
	hm::disp::edge_neighbors(d, h);
	json out = json::array();
	for (int i = 0; i < 4; ++i)
	{
		MapDisp *n = hm::disp::get(h[i]);
		out.push_back(n ? json(hm::face::id(hm::disp::face(n))) : json(nullptr));
	}
	return out;
}

json describe(MapFace *f, MapDisp *d)
{
	Vec3 mins, maxs;
	hm::disp::bounds(d, mins, maxs);
	json j = face_ref(f);
	j["power"] = hm::disp::power(d);
	j["width"] = hm::disp::width(d);
	j["vertex_count"] = hm::disp::vert_count(d);
	j["elevation"] = hm::disp::elevation(d);
	j["flags"] = flags_json(hm::disp::flags(d));
	j["start_position"] = v3(hm::disp::start_position(d));
	j["bounds"] = {v3(mins), v3(maxs)};
	j["neighbors"] = neighbors_json(d); // edge neighbour face ids: west, north, east, south
	return j;
}

int power_arg(const json &a, const char *key, int def)
{
	int p = (int)mcp::args::integer_or(a, key, def);
	if (p < 2 || p > 4)
		throw ToolError(std::format("'{}' must be 2, 3 or 4 (got {})", key, p));
	return p;
}

// Full grid (count values) or sparse [{index, value}] entries.
template <class Fn> int for_each_value(const json &arr, int count, const char *name, Fn fn)
{
	if (!arr.is_array())
		throw ToolError(std::format("'{}' must be an array", name));
	int applied = 0;
	bool sparse = !arr.empty() && arr[0].is_object();
	if (!sparse && (int)arr.size() != count)
		throw ToolError(std::format("'{}' has {} entries; expected the full grid of {} values or sparse [{{index, value}}] entries",
		                            name, arr.size(), count));
	for (size_t i = 0; i < arr.size(); ++i)
	{
		const json &e = arr[i];
		int index = sparse ? (int)mcp::args::integer(e, "index") : (int)i;
		if (index < 0 || index >= count)
			throw ToolError(std::format("'{}': vertex index {} out of range 0..{}", name, index, count - 1));
		const json &value = sparse ? e.at("value") : e;
		fn(index, value);
		++applied;
	}
	return applied;
}

Vec3 vec3_value(const json &v, const char *name)
{
	if (!v.is_array() || v.size() != 3)
		throw ToolError(std::format("'{}' values must be [x, y, z]", name));
	return {v[0].get<float>(), v[1].get<float>(), v[2].get<float>()};
}

// --- paint brush --------------------------------------------------------------------------------
enum class Falloff
{
	Smooth,
	Linear,
	None
};

float weight(Falloff f, float dist, float radius)
{
	float t = dist / radius;
	if (t >= 1.0f)
		return 0.0f;
	switch (f)
	{
	case Falloff::Linear:
		return 1.0f - t;
	case Falloff::None:
		return 1.0f;
	default:
		return 0.5f + 0.5f * std::cos(t * 3.14159265f); // cosine falloff
	}
}

Falloff falloff_arg(const json &a)
{
	std::string s = mcp::args::str_or(a, "falloff", "smooth");
	if (s == "smooth")
		return Falloff::Smooth;
	if (s == "linear")
		return Falloff::Linear;
	if (s == "none")
		return Falloff::None;
	throw ToolError("'falloff' must be smooth, linear or none");
}

// "normal" (per-face normal), "x"/"y"/"z" or [x, y, z]. Returns false when per-face normal is requested.
bool direction_arg(const json &a, Vec3 &dir)
{
	if (!a.contains("direction") || (a["direction"].is_string() && a["direction"] == "normal"))
		return false;
	const json &v = a["direction"];
	if (v.is_string())
	{
		std::string s = v.get<std::string>();
		if (s == "x")
			dir = {1, 0, 0};
		else if (s == "y")
			dir = {0, 1, 0};
		else if (s == "z")
			dir = {0, 0, 1};
		else
			throw ToolError("'direction' must be normal, x, y, z or [x, y, z]");
		return true;
	}
	dir = vec3_value(v, "direction");
	float len = length(dir);
	if (len == 0)
		throw ToolError("'direction' vector must be non-zero");
	dir = dir * (1.0f / len);
	return true;
}

bool sphere_touches(MapDisp *d, Vec3 c, float r)
{
	Vec3 mins, maxs;
	hm::disp::bounds(d, mins, maxs);
	return c.x + r >= mins.x && c.x - r <= maxs.x && c.y + r >= mins.y && c.y - r <= maxs.y && c.z + r >= mins.z &&
	       c.z - r <= maxs.z;
}

// --- tools ---------------------------------------------------------------------------------------
json faces_schema(const char *desc) { return mcp::schema::array(mcp::schema::any(kFaceRefSchemaDesc), desc); }

void register_disp_tools()
{
	{
		mcp::Tool t;
		t.name = "disp_create";
		t.description = "Create displacements on undisplaced quads.";
		t.input_schema = mcp::schema::object(
		    {{"faces", faces_schema("")},
		     {"power", mcp::schema::integer("2..4; vertices=(2^power+1)^2; default 3")},
		     {"elevation", mcp::schema::number("Face-normal offset (default 0)")}},
		    {"faces"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = faces_arg(doc, a, "faces");
			int power = power_arg(a, "power", 3);
			float elevation = (float)mcp::args::num_or(a, "elevation", 0.0);
			for (MapFace *f : faces)
				hm::disp::validate_create(f);

			hm::Undo undo(doc, "Displacement Create");
			keep_solids(undo, faces);
			json out = json::array();
			for (MapFace *f : faces)
			{
				MapDisp *d = hm::disp::create(doc, f, power, elevation);
				out.push_back(describe(f, d));
			}
			finish(doc);
			return mcp::Result().json({{"displacements", out}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_destroy";
		t.description = "Destroy displacements.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema("")}}, {"faces"});
		t.destructive = true;
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			hm::Undo undo(doc, "Displacement Destroy");
			keep_solids(undo, faces);
			for (MapFace *f : faces)
				hm::disp::destroy(doc, f);
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_get";
		t.description = "Read row-major grids: 0-based index=row*(2^power+1)+col. "
		                "Vertex=flat+elevation*face_normal+offset+normal*distance.";
		t.input_schema = mcp::schema::object(
		    {{"face", mcp::schema::any(kFaceRefSchemaDesc)},
		     {"include", mcp::schema::array(mcp::schema::enumeration({"positions", "distances", "normals", "offsets", "offset_normals",
		                                                              "alphas", "flat_positions", "vertex_normals"},
		                                                             ""),
		                                   "(default all); []=metadata")}},
		    {"face"});
		t.read_only = true;
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			MapFace *f = face_arg(doc, a, "face");
			MapDisp *d = hm::disp::require(f);
			std::set<std::string> inc;
			if (a.contains("include"))
				for (const json &s : a["include"])
					inc.insert(s.get<std::string>());
			auto want = [&](const char *k) { return !a.contains("include") || inc.count(k); };

			json out = describe(f, d);
			int n = hm::disp::vert_count(d);
			const CoreDispVert_t *v = hm::disp::verts(d);
			auto channel = [&](const char *key, auto get) {
				if (!want(key))
					return;
				json arr = json::array();
				for (int i = 0; i < n; ++i)
					arr.push_back(get(v[i]));
				out[key] = std::move(arr);
			};
			channel("positions", [](const CoreDispVert_t &c) { return v3(c.m_Vert); });
			channel("distances", [](const CoreDispVert_t &c) { return json(c.m_FieldDistance); });
			channel("normals", [](const CoreDispVert_t &c) { return v3(c.m_FieldVector); });
			channel("offsets", [](const CoreDispVert_t &c) { return v3(c.m_SubdivPos); });
			channel("offset_normals", [](const CoreDispVert_t &c) { return v3(c.m_SubdivNormal); });
			channel("alphas", [](const CoreDispVert_t &c) { return json(c.m_Alpha); });
			channel("flat_positions", [](const CoreDispVert_t &c) { return v3(c.m_FlatVert); });
			channel("vertex_normals", [](const CoreDispVert_t &c) { return v3(c.m_Normal); });
			return mcp::Result().json(out);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_set";
		t.description = "Write row-major (2^power+1)^2 grids or sparse [{index,value}], 0-based. "
		                "Distance with zero normal uses face normal.";
		t.input_schema = mcp::schema::object(
		    {{"face", mcp::schema::any(kFaceRefSchemaDesc)},
		     {"distances", mcp::schema::array(mcp::schema::any(""), "")},
		     {"normals", mcp::schema::array(mcp::schema::any(""), "XYZ")},
		     {"offsets", mcp::schema::array(mcp::schema::any(""), "XYZ")},
		     {"alphas", mcp::schema::array(mcp::schema::any(""), "0..255")}},
		    {"face"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			MapFace *f = face_arg(doc, a, "face");
			hm::disp::require(f);
			if (!a.contains("distances") && !a.contains("normals") && !a.contains("offsets") && !a.contains("alphas"))
				throw ToolError("give at least one of distances, normals, offsets, alphas");

			hm::Undo undo(doc, "Displacement Edit");
			undo.keep(hm::face::owner(f));
			MapDisp *d = hm::disp::require(f);
			int n = hm::disp::vert_count(d);
			CoreDispVert_t *v = hm::disp::verts(d);
			Vec3 normal = face_normal(f);
			json counts;
			if (a.contains("normals"))
				counts["normals"] = for_each_value(a["normals"], n, "normals", [&](int i, const json &val) {
					Vec3 dir = vec3_value(val, "normals");
					float len = length(dir);
					v[i].m_FieldVector = len > 0 ? dir * (1.0f / len) : Vec3{};
				});
			if (a.contains("distances"))
				counts["distances"] = for_each_value(a["distances"], n, "distances", [&](int i, const json &val) {
					v[i].m_FieldDistance = val.get<float>();
					if (is_zero(v[i].m_FieldVector))
						v[i].m_FieldVector = normal;
				});
			if (a.contains("offsets"))
				counts["offsets"] = for_each_value(a["offsets"], n, "offsets", [&](int i, const json &val) {
					v[i].m_SubdivPos = vec3_value(val, "offsets");
				});
			if (a.contains("alphas"))
				counts["alphas"] = for_each_value(a["alphas"], n, "alphas", [&](int i, const json &val) {
					v[i].m_Alpha = std::clamp(val.get<float>(), 0.0f, 255.0f);
				});
			hm::disp::update(d);
			hm::disp::post_update(doc, f);
			finish(doc);
			json out = describe(f, d);
			out["updated"] = counts;
			return mcp::Result().json(out);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_paint";
		t.description = "Spherical paint: raise/lower translate, set=flat-base height, smooth=nearby average, alpha=add/clamp 0..255.";
		t.input_schema = mcp::schema::object(
		    {{"faces", faces_schema("Default all touched displacements")},
		     {"center", mcp::schema::vec3("World XYZ/units")},
		     {"radius", mcp::schema::number("")},
		     {"mode", mcp::schema::enumeration({"raise", "lower", "smooth", "set", "alpha"}, "(default raise)")},
		     {"amount", mcp::schema::number("Distance/height/delta; smooth 0..1")},
		     {"falloff", mcp::schema::enumeration({"smooth", "linear", "none"}, "(default smooth)")},
		     {"direction", mcp::schema::any("normal (default), x/y/z, or XYZ vector")}},
		    {"center", "radius", "amount"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			auto c = mcp::args::vec3(a, "center");
			Vec3 center{c.x, c.y, c.z};
			float radius = (float)mcp::args::num(a, "radius");
			if (radius <= 0)
				throw ToolError("'radius' must be > 0");
			float amount = (float)mcp::args::num(a, "amount");
			std::string mode = mcp::args::str_or(a, "mode", "raise");
			if (mode != "raise" && mode != "lower" && mode != "smooth" && mode != "set" && mode != "alpha")
				throw ToolError("'mode' must be raise, lower, smooth, set or alpha");
			Falloff falloff = falloff_arg(a);
			Vec3 fixedDir;
			bool hasDir = direction_arg(a, fixedDir);

			std::vector<MapFace *> faces = a.contains("faces") ? disp_faces_arg(doc, a, "faces") : hm::disp::all_faces(doc);
			std::erase_if(faces, [&](MapFace *f) { return !sphere_touches(hm::disp::require(f), center, radius); });
			if (faces.empty())
				throw ToolError("the brush does not touch any displacement");

			hm::Undo undo(doc, "Displacement Paint");
			keep_solids(undo, faces);

			// Smooth: sample every vertex of the touched displacements so smoothing crosses seams.
			std::vector<Vec3> samples;
			if (mode == "smooth")
				for (MapFace *f : faces)
				{
					MapDisp *d = hm::disp::require(f);
					const CoreDispVert_t *v = hm::disp::verts(d);
					int n = hm::disp::vert_count(d);
					for (int i = 0; i < n; ++i)
						samples.push_back(hm::vec3(v[i].m_Vert));
				}

			int modified = 0;
			for (MapFace *f : faces)
			{
				MapDisp *d = hm::disp::require(f);
				Vec3 dir = hasDir ? fixedDir : face_normal(f);
				const CoreDispVert_t *v = hm::disp::verts(d);
				int n = hm::disp::vert_count(d);
				std::vector<std::pair<int, Vec3>> positions;
				std::vector<std::pair<int, float>> alphas;
				for (int i = 0; i < n; ++i)
				{
					const Vec3 p = hm::vec3(v[i].m_Vert);
					float w = weight(falloff, length(p - center), radius);
					if (w <= 0)
						continue;
					if (mode == "alpha")
					{
						alphas.push_back({i, std::clamp(v[i].m_Alpha + amount * w, 0.0f, 255.0f)});
						continue;
					}
					float delta;
					if (mode == "raise")
						delta = amount * w;
					else if (mode == "lower")
						delta = -amount * w;
					else if (mode == "set")
						delta = (amount - dot(p - hm::vec3(v[i].m_FlatVert), dir)) * w;
					else
					{
						float sum = 0, wsum = 0;
						for (Vec3 sample : samples)
						{
							float sw = weight(Falloff::Smooth, length(sample - p), radius);
							sum += dot(sample, dir) * sw;
							wsum += sw;
						}
						delta = wsum > 0 ? (sum / wsum - dot(p, dir)) * std::clamp(amount, 0.0f, 1.0f) * w : 0.0f;
					}
					positions.push_back({i, p + dir * delta});
				}
				modified += (int)(positions.size() + alphas.size());
				if (!positions.empty())
					hm::disp::paint_positions(d, positions);
				if (!alphas.empty())
					hm::disp::paint_alphas(d, alphas);
			}
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}, {"vertices_modified", modified}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_heightmap";
		t.description = "Bilinear world-XY heights: vertex=flat+face_normal*height*scale.";
		t.input_schema = mcp::schema::object(
		    {{"faces", faces_schema("")},
		     {"heights", mcp::schema::array(mcp::schema::array(mcp::schema::number(""), ""), ">=2 rows (+Y) and columns (+X)")},
		     {"bounds", mcp::schema::any("[[minX,minY],[maxX,maxY]]; default faces' XY bounds")},
		     {"scale", mcp::schema::number("(default 1)")}},
		    {"faces", "heights"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			if (!a.contains("heights") || !a["heights"].is_array() || a["heights"].size() < 2 || !a["heights"][0].is_array() ||
			    a["heights"][0].size() < 2)
				throw ToolError("'heights' must be a 2D array with at least 2 rows and 2 columns");
			const json &h = a["heights"];
			size_t rows = h.size(), cols = h[0].size();
			std::vector<float> grid(rows * cols);
			for (size_t r = 0; r < rows; ++r)
			{
				if (!h[r].is_array() || h[r].size() != cols)
					throw ToolError(std::format("'heights' row {} has {} entries; expected {}", r, h[r].size(), cols));
				for (size_t cidx = 0; cidx < cols; ++cidx)
					grid[r * cols + cidx] = h[r][cidx].get<float>();
			}
			float scale = (float)mcp::args::num_or(a, "scale", 1.0);

			hm::Undo undo(doc, "Displacement Heightmap");
			keep_solids(undo, faces);

			float minx = 0, miny = 0, maxx = 0, maxy = 0;
			if (a.contains("bounds"))
			{
				const json &b = a["bounds"];
				if (!b.is_array() || b.size() != 2 || b[0].size() != 2 || b[1].size() != 2)
					throw ToolError("'bounds' must be [[min_x, min_y], [max_x, max_y]]");
				minx = b[0][0].get<float>(), miny = b[0][1].get<float>();
				maxx = b[1][0].get<float>(), maxy = b[1][1].get<float>();
			}
			else
			{
				bool first = true;
				for (MapFace *f : faces)
				{
					MapDisp *d = hm::disp::require(f);
					const CoreDispVert_t *v = hm::disp::verts(d);
					for (int i = 0, n = hm::disp::vert_count(d); i < n; ++i)
					{
						const auto &p = v[i].m_FlatVert;
						if (first)
							minx = maxx = p.x, miny = maxy = p.y, first = false;
						minx = std::min(minx, p.x), maxx = std::max(maxx, p.x);
						miny = std::min(miny, p.y), maxy = std::max(maxy, p.y);
					}
				}
			}
			if (maxx <= minx || maxy <= miny)
				throw ToolError("height field area is degenerate in X or Y (faces must span an XY area; use `bounds`)");

			auto sample = [&](float x, float y) {
				float u = std::clamp((x - minx) / (maxx - minx), 0.0f, 1.0f) * (cols - 1);
				float v = std::clamp((y - miny) / (maxy - miny), 0.0f, 1.0f) * (rows - 1);
				size_t c0 = std::min((size_t)u, cols - 2), r0 = std::min((size_t)v, rows - 2);
				float fu = u - c0, fv = v - r0;
				float h00 = grid[r0 * cols + c0], h01 = grid[r0 * cols + c0 + 1];
				float h10 = grid[(r0 + 1) * cols + c0], h11 = grid[(r0 + 1) * cols + c0 + 1];
				return (h00 * (1 - fu) + h01 * fu) * (1 - fv) + (h10 * (1 - fu) + h11 * fu) * fv;
			};

			int modified = 0;
			for (MapFace *f : faces)
			{
				MapDisp *d = hm::disp::require(f);
				Vec3 normal = face_normal(f);
				const CoreDispVert_t *v = hm::disp::verts(d);
				int n = hm::disp::vert_count(d);
				std::vector<std::pair<int, Vec3>> positions;
				positions.reserve(n);
				for (int i = 0; i < n; ++i)
				{
					const auto &p = v[i].m_FlatVert;
					positions.push_back({i, hm::vec3(p) + normal * (sample(p.x, p.y) * scale)});
				}
				hm::disp::paint_positions(d, positions);
				modified += n;
			}
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}, {"vertices_modified", modified},
			                           {"bounds", {{minx, miny}, {maxx, maxy}}}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_noise";
		t.description = "Perlin offsets along vertex normals.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema("")},
		                                      {"min", mcp::schema::number("")},
		                                      {"max", mcp::schema::number("!=min")}},
		                                     {"faces", "min", "max"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			float mn = (float)mcp::args::num(a, "min"), mx = (float)mcp::args::num(a, "max");
			if (mn == mx)
				throw ToolError("'min' and 'max' must differ");
			hm::Undo undo(doc, "Displacement Noise");
			keep_solids(undo, faces);
			for (MapFace *f : faces)
				hm::disp::noise(hm::disp::require(f), mn, mx);
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_subdivide";
		t.description = "Catmull-Clark subdivision of faces together.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema("")}}, {"faces"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			hm::disp::subdivide(faces); // records its own "Subdivision" undo step
			for (MapFace *f : faces)
				hm::disp::post_update(doc, f);
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_sew";
		t.description = "Sew edges/corners; plain faces fixed; selects faces.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema(">=2; >=1 displacement")}}, {"faces"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = faces_arg(doc, a, "faces");
			if (faces.size() < 2)
				throw ToolError("sewing needs at least two faces");
			bool anyDisp = false;
			for (MapFace *f : faces)
				anyDisp |= hm::disp::of(f) != nullptr;
			if (!anyDisp)
				throw ToolError("none of the faces has a displacement");
			hm::Undo undo(doc, "Displacement Sewing");
			keep_solids(undo, faces, true);
			hm::disp::sew(doc, faces);
			finish(doc);
			return mcp::Result().json({{"faces", face_refs(faces)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_set_power";
		t.description = "Resample displacement power, keeping shape.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema("")},
		                                      {"power", mcp::schema::integer("2..4")}},
		                                     {"faces", "power"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			int power = power_arg(a, "power", 3);
			hm::Undo undo(doc, "Displacement Power");
			keep_solids(undo, faces);
			json out = json::array();
			for (MapFace *f : faces)
			{
				MapDisp *d = hm::disp::require(f);
				if (hm::disp::power(d) != power)
					hm::disp::resample(d, power);
				hm::disp::post_update(doc, f);
				out.push_back(describe(f, d));
			}
			finish(doc);
			return mcp::Result().json({{"displacements", out}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_set_flags";
		t.description = "Set supplied collision flags.";
		t.input_schema = mcp::schema::object({{"faces", faces_schema("")},
		                                      {"no_physics_collide", mcp::schema::boolean("")},
		                                      {"no_hull_collide", mcp::schema::boolean("")},
		                                      {"no_ray_collide", mcp::schema::boolean("")}},
		                                     {"faces"});
		t.handler = [](const json &a) {
			MapDoc *doc = hm::doc::require();
			std::vector<MapFace *> faces = disp_faces_arg(doc, a, "faces");
			struct FlagArg
			{
				const char *key;
				int bit;
			};
			const FlagArg flagArgs[] = {{"no_physics_collide", CCoreDispInfo::SURF_NOPHYSICS_COLL},
			                            {"no_hull_collide", CCoreDispInfo::SURF_NOHULL_COLL},
			                            {"no_ray_collide", CCoreDispInfo::SURF_NORAY_COLL}};
			int setMask = 0, clearMask = 0;
			for (const FlagArg &fa : flagArgs)
				if (a.contains(fa.key))
					(a[fa.key].get<bool>() ? setMask : clearMask) |= fa.bit;
			if (!setMask && !clearMask)
				throw ToolError("give at least one of no_physics_collide, no_hull_collide, no_ray_collide");
			hm::Undo undo(doc, "Displacement Flags");
			keep_solids(undo, faces);
			json out = json::array();
			for (MapFace *f : faces)
			{
				MapDisp *d = hm::disp::require(f);
				hm::disp::set_flags(d, (hm::disp::flags(d) | setMask) & ~clearMask);
				json j = face_ref(f);
				j["flags"] = flags_json(hm::disp::flags(d));
				out.push_back(j);
			}
			finish(doc);
			return mcp::Result().json({{"displacements", out}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "disp_list";
		t.description = "List map displacements.";
		t.input_schema = mcp::schema::object({});
		t.read_only = true;
		t.handler = [](const json &) {
			MapDoc *doc = hm::doc::require();
			json out = json::array();
			for (MapFace *f : hm::disp::all_faces(doc))
				out.push_back(describe(f, hm::disp::require(f)));
			return mcp::Result().json({{"count", out.size()}, {"displacements", out}});
		};
		mcp::register_tool(std::move(t));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_disp_tools)
