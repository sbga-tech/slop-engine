#include "mcp/prelude.h"

// Texture / material tools: browsing, previews, application and face UV editing.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "mapface.h"
#include "options.h"
#include "mcp/brushes.h"
#include "mcp/core.h"
#include "mcp/textures.h"
#include "mcp/tools.h"
#include "mcp/image.h"

using mcp::json;
using mcp::ToolError;
using namespace hm;

namespace
{
std::string lower(std::string s)
{
	for (char &c : s)
		c = (char)std::tolower((unsigned char)c);
	return s;
}

// Case-insensitive substring search; npos when absent.
size_t ifind(const std::string &hay, const std::string &needle) { return lower(hay).find(lower(needle)); }

json vec3_json(const Vector4D &v) { return json::array({v[0], v[1], v[2]}); }

json alignment_json(MapFace *f)
{
	int a = tex::alignment(f);
	json out = json::array();
	if (a & TEXTURE_ALIGN_WORLD)
		out.push_back("world");
	if (a & TEXTURE_ALIGN_FACE)
		out.push_back("face");
	return out;
}

json face_uv_json(MapFace *f)
{
	const tex::Texture &t = tex::texture(f);
	tex::EditorTexture *et = tex::face_texture(f);
	return {
	    {"id", face::id(f)},
	    {"solid", obj::id(static_cast<MapClass *>(face::owner(f)))},
	    {"index", face::index_in_owner(f)},
	    {"material", t.texture},
	    {"uaxis", vec3_json(t.UAxis)},
	    {"vaxis", vec3_json(t.VAxis)},
	    {"shift", json::array({t.UAxis[3], t.VAxis[3]})},
	    {"scale", json::array({t.scale[0], t.scale[1]})},
	    {"rotation", t.rotate},
	    {"lightmap_scale", t.nLightmapScale},
	    {"alignment", alignment_json(f)},
	    {"texture_size", et ? json::array({tex::width(et), tex::height(et)}) : json(nullptr)},
	};
}

json texture_json(tex::EditorTexture *t)
{
	return {
	    {"name", tex::name(t)},
	    {"width", tex::width(t)},
	    {"height", tex::height(t)},
	    {"keywords", tex::keywords(t)},
	    {"dummy", tex::is_dummy(t)},
	};
}

// --- face selection ----------------------------------------------------------------------------
struct FaceRef
{
	MapFace *face;
	MapSolid *solid;
};

void add_solid_faces(std::vector<FaceRef> &out, MapSolid *s)
{
	int n = solid::face_count(s);
	for (int i = 0; i < n; ++i)
		out.push_back({solid::face(s, i), s});
}

// Every face of the solids in / below `o` (solids, entities, groups, the world).
void add_object_faces(std::vector<FaceRef> &out, MapClass *o)
{
	if (MapSolid *s = solid::cast(o))
		add_solid_faces(out, s);
	obj::for_each_descendant(o, [&](MapClass *c) {
		if (MapSolid *s = solid::cast(c))
			add_solid_faces(out, s);
		return true;
	});
}

const json faces_schema = {
    {"type", "array"},
    {"items", {{"anyOf", json::array({
                              {{"type", "integer"}},
                              {{"type", "object"},
                               {"properties", {{"solid", {{"type", "integer"}}}, {"face", {{"type", "integer"}}}}},
                               {"required", json::array({"solid", "face"})},
                               {"additionalProperties", false}},
                          })}}},
    {"description", "Side ids/{solid:id,face:0-based index}"},
};
const char *const kIdsDesc = "";
const char *const kFallbackDesc = "ids=descendants; no faces/ids=selection.";
const json face_filter_schema = {
    {"description", "ids only; unit normals; min_dot=.9 default; sides |nz|<=.1; top/bottom=+/-z"},
    {"oneOf", json::array({
                  mcp::schema::enumeration({"top", "bottom", "sides", "+x", "-x", "+y", "-y", "+z", "-z"}, ""),
                  mcp::schema::object({
                      {"normal", mcp::schema::vec3("")},
                      {"min_dot", {{"type", "number"}, {"minimum", -1}, {"maximum", 1}, {"description", ""}}},
                  }, {"normal"}),
              })},
};
const json scale_schema = {
    {"description", "Nonzero world units/texel: scalar/[u,v]; XOR uv_scale"},
    {"oneOf", json::array({mcp::schema::number(""), mcp::schema::vec2("")})},
};
const json detail_schema = mcp::schema::enumeration({"summary", "full"}, "Default summary; full=faces");

brush::FaceFilter parse_face_filter(const json &a)
{
	const json &value = a.at("face_filter");
	if (value.is_string())
		return brush::face_filter(value.get<std::string>());
	if (!value.is_object())
		throw ToolError("'face_filter' must be a direction name or {normal:[x,y,z], min_dot:0.9}");
	auto n = mcp::args::vec3(value, "normal");
	double length = std::sqrt(double(n.x) * n.x + double(n.y) * n.y + double(n.z) * n.z);
	if (!std::isfinite(length) || length < 1e-6)
		throw ToolError("'face_filter.normal' must be a finite, non-zero vector");
	brush::FaceFilter filter;
	filter.normal = {(float)(n.x / length), (float)(n.y / length), (float)(n.z / length)};
	filter.min_dot = (float)mcp::args::num_or(value, "min_dot", 0.9);
	if (!std::isfinite(filter.min_dot) || filter.min_dot < -1 || filter.min_dot > 1)
		throw ToolError("'face_filter.min_dot' must be between -1 and 1");
	return filter;
}

bool parse_scale(const json &a, float (&out)[2])
{
	bool scale = mcp::args::has(a, "scale"), uvScale = mcp::args::has(a, "uv_scale");
	if (scale && uvScale)
		throw ToolError("pass only one of 'scale' and 'uv_scale'");
	if (!scale && !uvScale)
		return false;
	const char *key = scale ? "scale" : "uv_scale";
	const json &value = a.at(key);
	if (value.is_number())
		out[0] = out[1] = value.get<float>();
	else if (value.is_array() && value.size() == 2 && value[0].is_number() && value[1].is_number())
	{
		out[0] = value[0].get<float>();
		out[1] = value[1].get<float>();
	}
	else
		throw ToolError(std::format("'{}' must be a number or [u, v]", key));
	if (!std::isfinite(out[0]) || !std::isfinite(out[1]) || out[0] == 0 || out[1] == 0)
		throw ToolError(std::format("'{}' components must be finite and non-zero", key));
	return true;
}

// Faces from args.faces / args.ids, falling back to the selection. Duplicates removed, order kept.
std::vector<FaceRef> collect_faces(MapDoc *d, const json &a)
{
	std::vector<FaceRef> out;
	if (mcp::args::has(a, "faces"))
	{
		const json &faces = a.at("faces");
		if (!faces.is_array())
			throw ToolError("argument 'faces' must be an array of face ids or {solid, face} objects");
		for (const json &e : faces)
		{
			if (e.is_number_integer())
			{
				int id = e.get<int>();
				MapFace *f = face::find_by_id(d, id);
				if (!f)
					throw ToolError(std::format("no face with id {}", id));
				out.push_back({f, face::owner(f)});
			}
			else if (e.is_object() && e.contains("solid") && e.contains("face"))
			{
				MapClass *o = obj::require_by_id(d, e.at("solid").get<int>());
				MapSolid *s = solid::cast(o);
				if (!s)
					throw ToolError(std::format("object {} is not a solid", e.at("solid").get<int>()));
				int idx = e.at("face").get<int>();
				if (idx < 0 || idx >= solid::face_count(s))
					throw ToolError(std::format("solid {} has {} faces; face index {} is out of range", obj::id(o), solid::face_count(s), idx));
				out.push_back({solid::face(s, idx), s});
			}
			else
				throw ToolError("each 'faces' entry must be a face id or {solid, face}");
		}
	}
	const size_t explicitCount = out.size();
	for (int id : mcp::args::ids_or_empty(a, "ids"))
		add_object_faces(out, obj::require_by_id(d, id));
	if (mcp::args::has(a, "face_filter"))
	{
		if (!mcp::args::has(a, "ids"))
			throw ToolError("'face_filter' requires 'ids'; omit it when targeting explicit faces or the selection");
		const auto filter = parse_face_filter(a);
		out.erase(std::remove_if(out.begin() + explicitCount, out.end(), [&](const FaceRef &r) {
			Vec3 normal;
			float dist;
			face::plane(r.face, normal, dist);
			return !filter.matches(normal);
		}), out.end());
	}
	if (!mcp::args::has(a, "faces") && !mcp::args::has(a, "ids"))
	{
		for (MapClass *o : sel::objects(d))
			add_object_faces(out, o);
		if (out.empty())
			throw ToolError("no faces given and nothing is selected: pass 'faces' or 'ids'");
	}
	if (out.empty())
		throw ToolError("no faces matched the given 'faces'/'ids' and face_filter");
	std::set<MapFace *> seen;
	std::vector<FaceRef> unique;
	for (const FaceRef &r : out)
		if (seen.insert(r.face).second)
			unique.push_back(r);
	return unique;
}

// Records every distinct solid in the undo step (must happen before any modification).
std::vector<MapSolid *> keep_solids(Undo &undo, const std::vector<FaceRef> &faces)
{
	std::vector<MapSolid *> solids;
	for (const FaceRef &r : faces)
		if (std::find(solids.begin(), solids.end(), r.solid) == solids.end())
			solids.push_back(r.solid);
	for (MapSolid *s : solids)
		undo.keep(static_cast<MapClass *>(s));
	return solids;
}

void finish_edit(MapDoc *d, const std::vector<MapSolid *> &solids)
{
	for (MapSolid *s : solids)
		doc::update_object(d, static_cast<MapClass *>(s));
	doc::set_modified(d);
	doc::update_all_views(d, MAPVIEW_UPDATE_OBJECTS);
}

json ids_json(const std::vector<MapSolid *> &solids)
{
	json out = json::array();
	for (MapSolid *s : solids)
		out.push_back(obj::id(static_cast<MapClass *>(s)));
	return out;
}

json faces_result(const std::vector<FaceRef> &faces)
{
	json out = json::array();
	for (const FaceRef &r : faces)
		out.push_back(face_uv_json(r.face));
	return out;
}

json edit_result(const json &a, const std::vector<FaceRef> &faces, const std::vector<MapSolid *> &solids)
{
	json out = {{"ids", ids_json(solids)}, {"count", faces.size()}};
	if (mcp::args::str_or(a, "detail", "summary") == "full")
		out["faces"] = faces_result(faces);
	return out;
}

// Material name -> {faces, solids} over the whole document (hidden objects included).
struct Usage
{
	int faces = 0;
	std::set<int> solids;
};
std::map<std::string, Usage> material_usage(MapDoc *d)
{
	std::map<std::string, Usage> out;
	std::vector<FaceRef> faces;
	add_object_faces(faces, static_cast<MapClass *>(doc::world(d)));
	for (const FaceRef &r : faces)
	{
		Usage &u = out[lower(tex::texture(r.face).texture)];
		u.faces++;
		u.solids.insert(obj::id(static_cast<MapClass *>(r.solid)));
	}
	return out;
}

// --- preview sheet -----------------------------------------------------------------------------
// Box-filtered downscale / nearest upscale of a tightly packed RGB image into dst (dw x dh).
void resample_rgb(const uint8_t *src, int sw, int sh, uint8_t *dst, int dw, int dh)
{
	for (int y = 0; y < dh; ++y)
	{
		int y0 = y * sh / dh, y1 = std::max(y0 + 1, (y + 1) * sh / dh);
		for (int x = 0; x < dw; ++x)
		{
			int x0 = x * sw / dw, x1 = std::max(x0 + 1, (x + 1) * sw / dw);
			unsigned sum[3] = {0, 0, 0};
			for (int sy = y0; sy < y1; ++sy)
				for (int sx = x0; sx < x1; ++sx)
				{
					const uint8_t *p = src + ((size_t)sy * sw + sx) * 3;
					sum[0] += p[0];
					sum[1] += p[1];
					sum[2] += p[2];
				}
			unsigned n = (unsigned)((y1 - y0) * (x1 - x0));
			uint8_t *q = dst + ((size_t)y * dw + x) * 3;
			q[0] = (uint8_t)(sum[0] / n);
			q[1] = (uint8_t)(sum[1] / n);
			q[2] = (uint8_t)(sum[2] / n);
		}
	}
}

struct PreviewCell
{
	std::string label;
	std::vector<uint8_t> rgb; // empty: no image
	int w = 0, h = 0;
};

// Contact sheet: `cell` px square per texture (aspect preserved), label strip below when labels.
std::vector<uint8_t> render_sheet(const std::vector<PreviewCell> &cells, int cell, bool labels)
{
	const int labelH = labels ? 16 : 0, pad = 4;
	int n = (int)cells.size();
	int cols = (int)std::ceil(std::sqrt((double)n)), rows = (n + cols - 1) / cols;
	int cw = cell + pad, ch = cell + labelH + pad;
	int W = cols * cw + pad, H = rows * ch + pad;

	BITMAPINFO bi{};
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = W;
	bi.bmiHeader.biHeight = -H; // top-down
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 32;
	bi.bmiHeader.biCompression = BI_RGB;
	uint8_t *bits = nullptr;
	HDC dc = CreateCompatibleDC(nullptr);
	HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, nullptr, 0);
	if (!bmp)
	{
		DeleteDC(dc);
		throw ToolError("failed to allocate the preview bitmap");
	}
	HGDIOBJ oldBmp = SelectObject(dc, bmp);
	std::fill(bits, bits + (size_t)W * H * 4, 0x30); // dark grey background
	for (int i = 0; i < n; ++i)
	{
		const PreviewCell &c = cells[i];
		int ox = pad + (i % cols) * cw, oy = pad + (i / cols) * ch;
		if (!c.rgb.empty())
		{
			double s = std::min((double)cell / c.w, (double)cell / c.h);
			int dw = std::max(1, (int)std::lround(c.w * s)), dh = std::max(1, (int)std::lround(c.h * s));
			std::vector<uint8_t> resized((size_t)dw * dh * 3);
			resample_rgb(c.rgb.data(), c.w, c.h, resized.data(), dw, dh);
			int cx = ox + (cell - dw) / 2, cy = oy + (cell - dh) / 2;
			for (int y = 0; y < dh; ++y)
				for (int x = 0; x < dw; ++x)
				{
					const uint8_t *p = resized.data() + ((size_t)y * dw + x) * 3;
					uint8_t *q = bits + ((size_t)(cy + y) * W + cx + x) * 4;
					q[0] = p[2];
					q[1] = p[1];
					q[2] = p[0];
					q[3] = 255;
				}
		}
		else
		{
			RECT r{ox, oy, ox + cell, oy + cell};
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, RGB(255, 80, 80));
			SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
			DrawTextA(dc, "no image", -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}
		if (labels)
		{
			RECT r{ox, oy + cell, ox + cell, oy + cell + labelH};
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, RGB(255, 255, 255));
			SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
			DrawTextA(dc, c.label.c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
		}
	}
	GdiFlush();
	std::vector<uint8_t> rgb((size_t)W * H * 3);
	for (size_t i = 0; i < (size_t)W * H; ++i)
	{
		rgb[i * 3 + 0] = bits[i * 4 + 2];
		rgb[i * 3 + 1] = bits[i * 4 + 1];
		rgb[i * 3 + 2] = bits[i * 4 + 0];
	}
	SelectObject(dc, oldBmp);
	DeleteObject(bmp);
	DeleteDC(dc);
	return util::encode_png(rgb.data(), W, H, 3, W * 3);
}

// --- texture replace (CMapDoc::ReplaceTextures semantics) --------------------------------------
enum class Match
{
	Exact,      // whole name equals find (case-insensitive)
	Substring,  // name contains find -> replaced by `replace` entirely
	Substitute, // name contains find -> only the matched part is replaced
};

Match parse_match(const std::string &s)
{
	if (s == "exact")
		return Match::Exact;
	if (s == "substring")
		return Match::Substring;
	if (s == "substitute")
		return Match::Substitute;
	throw ToolError("argument 'match' must be exact, substring or substitute");
}

// --- tools -------------------------------------------------------------------------------------
void register_texture_tools()
{
	{
		mcp::Tool t;
		t.name = "texture_search";
		t.description = "Active game; query=case-insensitive AND(empty=all); keyword=case-insensitive %keywords substring; sort=name asc(default),size=area desc/name asc; limit=50,offset=0.";
		t.input_schema = mcp::schema::object({
		    {"query", mcp::schema::string("")},
		    {"keyword", mcp::schema::string("")},
		    {"limit", mcp::schema::integer("")},
		    {"offset", mcp::schema::integer("")},
		    {"sort", mcp::schema::enumeration({"name", "size"}, "")},
		    {"used_in_map_only", mcp::schema::boolean("")},
		});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			const std::string query = lower(mcp::args::str_or(a, "query", ""));
			const std::string keyword = mcp::args::str_or(a, "keyword", "");
			const std::string sort = mcp::args::str_or(a, "sort", "name");
			int limit = (int)mcp::args::integer_or(a, "limit", 50);
			int offset = (int)mcp::args::integer_or(a, "offset", 0);
			bool usedOnly = mcp::args::boolean_or(a, "used_in_map_only", false);
			if (limit <= 0 || offset < 0)
				throw ToolError("'limit' must be > 0 and 'offset' >= 0");
			if (sort != "name" && sort != "size")
				throw ToolError("'sort' must be name or size");
			std::vector<std::string> terms;
			for (size_t pos = 0; pos < query.size();)
			{
				while (pos < query.size() && std::isspace((unsigned char)query[pos]))
					++pos;
				const size_t start = pos;
				while (pos < query.size() && !std::isspace((unsigned char)query[pos]))
					++pos;
				if (pos > start)
					terms.push_back(query.substr(start, pos - start));
			}
			std::map<std::string, Usage> usage;
			if (usedOnly)
				usage = material_usage(doc::require());
			struct Entry
			{
				tex::EditorTexture *texture;
				std::string name;
				int64_t area;
			};
			std::vector<Entry> matches;
			for (tex::EditorTexture *et : tex::all())
			{
				std::string name = lower(tex::name(et));
				if (!std::all_of(terms.begin(), terms.end(), [&](const std::string &term) { return name.find(term) != std::string::npos; }))
					continue;
				if (usedOnly && !usage.count(name))
					continue;
				if (!keyword.empty() && ifind(tex::keywords(et), keyword) == std::string::npos)
					continue;
				int64_t area = sort == "size" ? (int64_t)tex::width(et) * tex::height(et) : 0;
				matches.push_back({et, std::move(name), area});
			}
			std::sort(matches.begin(), matches.end(), [&](const Entry &x, const Entry &y) {
				return sort == "size" && x.area != y.area ? x.area > y.area : x.name < y.name;
			});
			json results = json::array();
			for (size_t i = (size_t)offset; i < matches.size() && results.size() < (size_t)limit; ++i)
			{
				json e = texture_json(matches[i].texture);
				if (usedOnly)
					e["faces_in_map"] = usage.at(matches[i].name).faces;
				results.push_back(std::move(e));
			}
			return mcp::Result().json({{"total", matches.size()}, {"offset", offset}, {"results", results},
			                          {"truncated", (size_t)offset + results.size() < matches.size()}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_keywords";
		t.description = "Loaded VMT keywords; limit=50,offset=0.";
		t.input_schema = mcp::schema::object({
		    {"limit", mcp::schema::integer("")},
		    {"offset", mcp::schema::integer("")},
		});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			auto keywords = tex::keywords_all();
			int limit = (int)mcp::args::integer_or(a, "limit", 50), offset = (int)mcp::args::integer_or(a, "offset", 0);
			if (limit <= 0 || offset < 0)
				throw ToolError("'limit' must be > 0 and 'offset' >= 0");
			json out = json::array();
			for (size_t i = (size_t)offset; i < keywords.size() && out.size() < (size_t)limit; ++i)
				out.push_back(keywords[i]);
			return mcp::Result().json({{"total", keywords.size()}, {"offset", offset}, {"keywords", out},
			                          {"truncated", (size_t)offset + out.size() < keywords.size()}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_info";
		t.description = "Metadata/map usage; summary default; full adds solid ids.";
		t.input_schema = mcp::schema::object({
		    {"name", mcp::schema::string("")},
		    {"detail", mcp::schema::enumeration({"summary", "full"}, "")},
		}, {"name"});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			tex::EditorTexture *et = tex::require(mcp::args::str(a, "name"));
			json out = texture_json(et);
			out["is_current"] = lower(tex::current()) == lower(tex::name(et));
			if (MapDoc *d = doc::active())
			{
				auto usage = material_usage(d);
				auto it = usage.find(lower(tex::name(et)));
				out["faces_in_map"] = it == usage.end() ? 0 : it->second.faces;
				out["solids_in_map"] = it == usage.end() ? 0 : it->second.solids.size();
				if (mcp::args::str_or(a, "detail", "summary") == "full")
					out["ids"] = it == usage.end() ? json::array() : json(it->second.solids);
			}
			return mcp::Result().json(out);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_preview";
		t.description = "PNG contact sheet; 1..64 names; size=256px (32..1024); labels=true.";
		t.input_schema = mcp::schema::object({
		    {"names", mcp::schema::array(mcp::schema::string(""), "")},
		    {"size", mcp::schema::integer("")},
		    {"labels", mcp::schema::boolean("")},
		}, {"names"});
		t.requires_doc = false;
		t.read_only = true;
		t.handler = [](const json &a) {
			const json &names = a.at("names");
			if (!names.is_array() || names.empty() || names.size() > 64)
				throw ToolError("'names' must be an array of 1..64 material names");
			int size = (int)mcp::args::integer_or(a, "size", 256);
			if (size < 32 || size > 1024)
				throw ToolError("'size' must be between 32 and 1024");
			bool labels = mcp::args::boolean_or(a, "labels", true);
			std::vector<PreviewCell> cells;
			json info = json::array();
			for (const json &n : names)
			{
				if (!n.is_string())
					throw ToolError("'names' entries must be strings");
				tex::EditorTexture *et = tex::require(n.get<std::string>());
				PreviewCell c;
				c.label = tex::name(et);
				c.rgb = tex::image_rgb(et, c.w, c.h);
				info.push_back({{"name", c.label}, {"width", c.w}, {"height", c.h}, {"has_image", !c.rgb.empty()}});
				cells.push_back(std::move(c));
			}
			std::vector<uint8_t> png = render_sheet(cells, size, labels);
			return mcp::Result().json({{"textures", info}, {"cell_size", size}}).image_png(png);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_used";
		t.description = "Map material counts incl.hidden,most used first; limit=50,offset=0.";
		t.input_schema = mcp::schema::object({
		    {"limit", mcp::schema::integer("")},
		    {"offset", mcp::schema::integer("")},
		});
		t.read_only = true;
		t.handler = [](const json &a) {
			int limit = (int)mcp::args::integer_or(a, "limit", 50), offset = (int)mcp::args::integer_or(a, "offset", 0);
			if (limit <= 0 || offset < 0)
				throw ToolError("'limit' must be > 0 and 'offset' >= 0");
			auto usage = material_usage(doc::require());
			std::vector<std::pair<std::string, const Usage *>> rows;
			for (auto &kv : usage)
				rows.emplace_back(kv.first, &kv.second);
			std::sort(rows.begin(), rows.end(), [](auto &x, auto &y) { return x.second->faces != y.second->faces ? x.second->faces > y.second->faces : x.first < y.first; });
			json out = json::array();
			for (size_t i = (size_t)offset; i < rows.size() && out.size() < (size_t)limit; ++i)
			{
				const auto &[name, u] = rows[i];
				tex::EditorTexture *et = tex::find(name);
				out.push_back({{"material", name}, {"faces", u->faces}, {"solids", u->solids.size()}, {"missing", !et || tex::is_dummy(et)}});
			}
			return mcp::Result().json({{"total", rows.size()}, {"offset", offset}, {"materials", out},
			                          {"truncated", (size_t)offset + out.size() < rows.size()}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_apply";
		t.description = "" + std::string(kFallbackDesc);
		t.input_schema = mcp::schema::object({
		    {"material", mcp::schema::string("")},
		    {"ids", mcp::schema::ids(kIdsDesc)},
		    {"faces", faces_schema},
		    {"face_filter", face_filter_schema},
		    {"scale", scale_schema},
		    {"uv_scale", {{"oneOf", scale_schema["oneOf"]}}},
		    {"detail", detail_schema},
		    {"keep_alignment", mcp::schema::boolean("Keep apparent size")},
		}, {"material"});
		t.handler = [](const json &a) {
			MapDoc *d = doc::require();
			std::string material = tex::name(tex::require(mcp::args::str(a, "material")));
			bool rescale = mcp::args::boolean_or(a, "keep_alignment", false);
			auto faces = collect_faces(d, a);
			float scale[2] = {};
			const bool hasScale = parse_scale(a, scale);
			Undo undo(d, "Apply Texture");
			auto solids = keep_solids(undo, faces);
			for (const FaceRef &r : faces)
			{
				tex::set_face_texture(r.face, material, rescale);
				if (hasScale)
				{
					auto &tx = tex::texture(r.face);
					tx.scale[0] = scale[0];
					tx.scale[1] = scale[1];
					tex::calc_coords(r.face);
				}
			}
			for (MapSolid *s : solids)
				tex::update_auto_visgroups(d, static_cast<MapClass *>(s));
			finish_edit(d, solids);
			return mcp::Result().json(edit_result(a, faces, solids));
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "face_uv_get";
		t.description = "limit=50,offset=0. " + std::string(kFallbackDesc);
		t.input_schema = mcp::schema::object({
		    {"faces", faces_schema}, {"ids", mcp::schema::ids(kIdsDesc)}, {"face_filter", face_filter_schema},
		    {"limit", mcp::schema::integer("")},
		    {"offset", mcp::schema::integer("")},
		});
		t.read_only = true;
		t.handler = [](const json &a) {
			auto faces = collect_faces(doc::require(), a);
			int limit = (int)mcp::args::integer_or(a, "limit", 50), offset = (int)mcp::args::integer_or(a, "offset", 0);
			if (limit <= 0 || offset < 0)
				throw ToolError("'limit' must be > 0 and 'offset' >= 0");
			json out = json::array();
			for (size_t i = (size_t)offset; i < faces.size() && out.size() < (size_t)limit; ++i)
				out.push_back(face_uv_json(faces[i].face));
			return mcp::Result().json({{"total", faces.size()}, {"offset", offset}, {"faces", out},
			                          {"truncated", (size_t)offset + out.size() < faces.size()}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "face_uv_set";
		t.description = "World unit axes reset rotation; rotation=absolute degrees after axes; shift=texels; lightmap_scale=world units/luxel>=1. " + std::string(kFallbackDesc);
		t.input_schema = mcp::schema::object({
		    {"faces", faces_schema},
		    {"ids", mcp::schema::ids(kIdsDesc)},
		    {"face_filter", face_filter_schema},
		    {"detail", detail_schema},
		    {"uaxis", mcp::schema::vec3("")},
		    {"vaxis", mcp::schema::vec3("")},
		    {"shift", mcp::schema::vec2("")},
		    {"scale", scale_schema},
		    {"uv_scale", {{"oneOf", scale_schema["oneOf"]}}},
		    {"rotation", mcp::schema::number("")},
		    {"lightmap_scale", mcp::schema::integer("")},
		});
		t.handler = [](const json &a) {
			MapDoc *d = doc::require();
			auto faces = collect_faces(d, a);
			bool any = false;
			for (const char *k : {"uaxis", "vaxis", "shift", "scale", "uv_scale", "rotation", "lightmap_scale"})
				any |= mcp::args::has(a, k);
			if (!any)
				throw ToolError("nothing to set: pass uaxis, vaxis, shift, scale/uv_scale, rotation and/or lightmap_scale");
			auto axis = [&](const char *key, bool &set) -> mcp::args::V3 {
				set = mcp::args::has(a, key);
				if (!set)
					return {};
				mcp::args::V3 v = mcp::args::vec3(a, key);
				float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
				if (len < 1e-6f)
					throw ToolError(std::format("'{}' must not be a zero vector", key));
				return {v.x / len, v.y / len, v.z / len};
			};
			bool hasU, hasV;
			mcp::args::V3 u = axis("uaxis", hasU), v = axis("vaxis", hasV);
			bool hasShift = mcp::args::has(a, "shift");
			float shift[2] = {}, scale[2] = {};
			const bool hasScale = parse_scale(a, scale);
			if (hasShift)
			{
				const json &s = a.at("shift");
				if (!s.is_array() || s.size() != 2 || !s[0].is_number() || !s[1].is_number())
					throw ToolError("'shift' must be [u, v]");
				shift[0] = s[0].get<float>();
				shift[1] = s[1].get<float>();
			}
			bool hasRot = mcp::args::has(a, "rotation");
			float rot = (float)mcp::args::num_or(a, "rotation", 0);
			bool hasLm = mcp::args::has(a, "lightmap_scale");
			int lm = (int)mcp::args::integer_or(a, "lightmap_scale", 16);
			if (hasLm && lm < 1)
				throw ToolError("'lightmap_scale' must be >= 1");

			Undo undo(d, "Apply Face Attributes");
			auto solids = keep_solids(undo, faces);
			for (const FaceRef &r : faces)
			{
				tex::Texture &tx = tex::texture(r.face);
				if (hasU)
				{
					tx.UAxis[0] = u.x;
					tx.UAxis[1] = u.y;
					tx.UAxis[2] = u.z;
				}
				if (hasV)
				{
					tx.VAxis[0] = v.x;
					tx.VAxis[1] = v.y;
					tx.VAxis[2] = v.z;
				}
				if (hasU || hasV)
					tx.rotate = 0; // Raw axes establish a new unrotated coordinate system.
				if (hasShift)
				{
					tx.UAxis[3] = shift[0];
					tx.VAxis[3] = shift[1];
				}
				if (hasScale)
				{
					tx.scale[0] = scale[0];
					tx.scale[1] = scale[1];
				}
				if (hasRot)
				{
					// CFaceEditMaterialPage::Apply: rotate by the delta, store the absolute value.
					tex::rotate_axes(r.face, rot - tx.rotate);
					tx.rotate = rot;
				}
				if (hasLm)
					tx.nLightmapScale = lm;
				tex::calc_coords(r.face);
			}
			finish_edit(d, solids);
			return mcp::Result().json(edit_result(a, faces, solids));
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "face_uv_justify";
		t.description = "fit scales; others shift; treat_as_one=combined extents. " + std::string(kFallbackDesc);
		t.input_schema = mcp::schema::object({
		    {"faces", faces_schema},
		    {"ids", mcp::schema::ids(kIdsDesc)},
		    {"face_filter", face_filter_schema},
		    {"detail", detail_schema},
		    {"mode", mcp::schema::enumeration({"fit", "left", "right", "top", "bottom", "center"}, "")},
		    {"treat_as_one", mcp::schema::boolean("")},
		}, {"mode"});
		t.handler = [](const json &a) {
			MapDoc *d = doc::require();
			auto faces = collect_faces(d, a);
			std::string mode = mcp::args::str(a, "mode");
			tex::Justify j;
			if (mode == "fit") j = TEXTURE_JUSTIFY_FIT;
			else if (mode == "left") j = TEXTURE_JUSTIFY_LEFT;
			else if (mode == "right") j = TEXTURE_JUSTIFY_RIGHT;
			else if (mode == "top") j = TEXTURE_JUSTIFY_TOP;
			else if (mode == "bottom") j = TEXTURE_JUSTIFY_BOTTOM;
			else if (mode == "center") j = TEXTURE_JUSTIFY_CENTER;
			else throw ToolError("'mode' must be fit, left, right, top, bottom or center");
			bool asOne = mcp::args::boolean_or(a, "treat_as_one", false) && faces.size() > 1;

			Undo undo(d, "Justify texture");
			auto solids = keep_solids(undo, faces);
			tex::Extents ext;
			if (asOne)
			{
				tex::face_extents(faces[0].face, ext);
				for (size_t i = 1; i < faces.size(); ++i)
					tex::merge_extents(ext, faces[i].face);
			}
			for (const FaceRef &r : faces)
			{
				if (!asOne)
					tex::face_extents(r.face, ext);
				tex::justify(r.face, j, ext);
			}
			finish_edit(d, solids);
			return mcp::Result().json(edit_result(a, faces, solids));
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "face_uv_align";
		t.description = "Keep shift/scale/rotation. " + std::string(kFallbackDesc);
		t.input_schema = mcp::schema::object({
		    {"faces", faces_schema},
		    {"ids", mcp::schema::ids(kIdsDesc)},
		    {"face_filter", face_filter_schema},
		    {"detail", detail_schema},
		    {"mode", mcp::schema::enumeration({"world", "face"}, "")},
		}, {"mode"});
		t.handler = [](const json &a) {
			MapDoc *d = doc::require();
			auto faces = collect_faces(d, a);
			std::string mode = mcp::args::str(a, "mode");
			tex::Alignment al;
			if (mode == "world") al = TEXTURE_ALIGN_WORLD;
			else if (mode == "face") al = TEXTURE_ALIGN_FACE;
			else throw ToolError("'mode' must be world or face");
			Undo undo(d, "Align texture");
			auto solids = keep_solids(undo, faces);
			for (const FaceRef &r : faces)
				tex::align(r.face, al);
			finish_edit(d, solids);
			return mcp::Result().json(edit_result(a, faces, solids));
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_replace";
		t.description = "Case-insensitive; scope=all,match=exact. selection includes children; substring replaces name,substitute replaces fragment; rescale keeps size.";
		t.input_schema = mcp::schema::object({
		    {"find", mcp::schema::string("")},
		    {"replace", mcp::schema::string("")},
		    {"scope", mcp::schema::enumeration({"all", "selection"}, "")},
		    {"match", mcp::schema::enumeration({"exact", "substring", "substitute"}, "")},
		    {"rescale", mcp::schema::boolean("")},
		    {"include_hidden", mcp::schema::boolean("")},
		    {"detail", detail_schema},
		}, {"find", "replace"});
		t.handler = [](const json &a) {
			MapDoc *d = doc::require();
			std::string find = mcp::args::str(a, "find");
			std::string replace = mcp::args::str(a, "replace");
			std::string scope = mcp::args::str_or(a, "scope", "all");
			Match match = parse_match(mcp::args::str_or(a, "match", "exact"));
			bool rescale = mcp::args::boolean_or(a, "rescale", false);
			bool hidden = mcp::args::boolean_or(a, "include_hidden", false);
			if (find.empty())
				throw ToolError("'find' must not be empty");
			if (match != Match::Substitute)
				replace = tex::name(tex::require(replace));

			std::vector<FaceRef> candidates;
			if (scope == "all")
				add_object_faces(candidates, static_cast<MapClass *>(doc::world(d)));
			else if (scope == "selection")
			{
				for (MapClass *o : sel::objects(d))
					add_object_faces(candidates, o);
				if (candidates.empty())
					throw ToolError("scope 'selection' but nothing is selected");
			}
			else
				throw ToolError("'scope' must be all or selection");

			struct Change
			{
				FaceRef ref;
				std::string newName;
			};
			std::vector<Change> changes;
			for (const FaceRef &r : candidates)
			{
				if (!hidden && !obj::visible(static_cast<MapClass *>(r.solid)))
					continue;
				std::string cur = tex::texture(r.face).texture;
				if (match == Match::Exact)
				{
					if (lower(cur) == lower(find))
						changes.push_back({r, replace});
					continue;
				}
				size_t pos = ifind(cur, find);
				if (pos == std::string::npos)
					continue;
				changes.push_back({r, match == Match::Substring ? replace : cur.substr(0, pos) + replace + cur.substr(pos + find.size())});
			}
			if (changes.empty())
				return mcp::Result().json(edit_result(a, {}, {}));

			std::vector<FaceRef> refs;
			for (const Change &c : changes)
				refs.push_back(c.ref);
			Undo undo(d, "Replace Textures");
			auto solids = keep_solids(undo, refs);
			std::set<std::string> missing;
			for (const Change &c : changes)
			{
				tex::EditorTexture *et = tex::find(c.newName);
				if (!et || tex::is_dummy(et))
					missing.insert(c.newName);
				tex::set_face_texture(c.ref.face, c.newName, rescale);
			}
			for (MapSolid *s : solids)
				tex::update_auto_visgroups(d, static_cast<MapClass *>(s));
			finish_edit(d, solids);
			json out = edit_result(a, refs, solids);
			if (!missing.empty())
				out["missing_materials"] = missing;
			return mcp::Result().json(out);
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_set_current";
		t.description = "";
		t.input_schema = mcp::schema::object({{"name", mcp::schema::string("")}}, {"name"});
		t.requires_doc = false;
		t.handler = [](const json &a) {
			tex::EditorTexture *et = tex::require(mcp::args::str(a, "name"));
			tex::set_current(et);
			return mcp::Result().json({{"current", tex::current()}, {"width", tex::width(et)}, {"height", tex::height(et)}});
		};
		mcp::register_tool(std::move(t));
	}
	{
		mcp::Tool t;
		t.name = "texture_lock";
		t.description = "No args reads; lock follows transforms,scale_lock stretches resize; alignment=new faces.";
		t.input_schema = mcp::schema::object({
		    {"lock", mcp::schema::boolean("")},
		    {"scale_lock", mcp::schema::boolean("")},
		    {"alignment", mcp::schema::enumeration({"world", "face"}, "")},
		});
		t.requires_doc = false;
		t.handler = [](const json &a) {
			auto state = [&]() {
				return json{{"lock", Options.IsLockingTextures() != FALSE},
				            {"scale_lock", Options.IsScaleLockingTextures() != FALSE},
				            {"alignment", Options.GetTextureAlignment() == TEXTURE_ALIGN_FACE ? "face" : "world"}};
			};
			if (mcp::args::has(a, "lock")) Options.SetLockingTextures(mcp::args::boolean_or(a, "lock", false));
			if (mcp::args::has(a, "scale_lock")) Options.SetScaleLockingTextures(mcp::args::boolean_or(a, "scale_lock", false));
			if (mcp::args::has(a, "alignment"))
				Options.SetTextureAlignment(mcp::args::str(a, "alignment") == "face" ? TEXTURE_ALIGN_FACE : TEXTURE_ALIGN_WORLD);
			return mcp::Result().json(state());
		};
		mcp::register_tool(std::move(t));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_texture_tools)
