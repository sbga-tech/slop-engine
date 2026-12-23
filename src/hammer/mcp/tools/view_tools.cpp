#include "mcp/prelude.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <format>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "mcp/views.h"
#include "mcp/log.h"
#include "mcp/tools.h"
#include "mcp/image.h"

namespace
{
using mcp::json;
namespace va = mcp::args;
namespace vs = mcp::schema;
namespace view = hm::view;
constexpr float kPi = 3.14159265358979323846f;

json vec(hm::Vec3 p) { return json::array({p.x, p.y, p.z}); }
hm::Vec3 vector_arg(const json &a, const char *key)
{
	auto p = va::vec3(a, key);
	if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
		throw mcp::ToolError(std::format("{} must contain finite coordinates", key));
	return {p.x, p.y, p.z};
}
float number(const json &a, const char *key, float fallback)
{
	double n = va::num_or(a, key, fallback);
	if (!std::isfinite(n) || std::abs(n) > std::numeric_limits<float>::max())
		throw mcp::ToolError(std::format("{} must be finite", key));
	return static_cast<float>(n);
}
float length(hm::Vec3 p) { return std::hypot(p.x, p.y, p.z); }
hm::Vec3 sub(hm::Vec3 a, hm::Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(hm::Vec3 a, hm::Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Bounds
{
	hm::Vec3 mins, maxs;
	hm::Vec3 center() const { return {(mins.x + maxs.x) / 2, (mins.y + maxs.y) / 2, (mins.z + maxs.z) / 2}; }
	void include(const Bounds &b)
	{
		mins = {std::min(mins.x, b.mins.x), std::min(mins.y, b.mins.y), std::min(mins.z, b.mins.z)};
		maxs = {std::max(maxs.x, b.maxs.x), std::max(maxs.y, b.maxs.y), std::max(maxs.z, b.maxs.z)};
	}
	void include(hm::MapClass *o)
	{
		hm::Vec3 lo, hi;
		hm::obj::bounds(o, lo, hi);
		include(Bounds{lo, hi});
	}
};
Bounds bounds(hm::MapDoc *d, const std::vector<int> &ids)
{
	if (ids.empty())
		throw mcp::ToolError("provide a non-empty array of object ids to fit");
	Bounds b{{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}};
	for (int id : ids)
		b.include(hm::obj::require_by_id(d, id));
	return b;
}
bool tool_only_solid(hm::MapSolid *solid, bool require_sky)
{
	bool sky = false;
	for (int i = 0; i < hm::solid::face_count(solid); ++i)
	{
		auto material = hm::face::tex(hm::solid::face(solid, i)).material;
		std::transform(material.begin(), material.end(), material.begin(), [](unsigned char c) { return char(std::tolower(c)); });
		std::replace(material.begin(), material.end(), '\\', '/');
		if (!material.starts_with("tools/"))
			return false;
		sky |= material.starts_with("tools/toolsskybox");
	}
	return sky || !require_sky;
}
Bounds fit_bounds(hm::MapDoc *d, const json &fit, bool playable = false, std::vector<Bounds> *pieces = nullptr)
{
	Bounds b{{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}};
	auto include = [&](hm::MapClass *o) {
		Bounds part;
		hm::obj::bounds(o, part.mins, part.maxs);
		b.include(part);
		if (pieces)
			pieces->push_back(part);
	};
	if (!fit.is_string())
	{
		for (int id : va::ids(json{{"fit", fit}}, "fit"))
			include(hm::obj::require_by_id(d, id));
		return b;
	}
	if (fit != "world")
		throw mcp::ToolError("fit must be an array of object ids or 'world'");
	hm::obj::for_each_descendant(hm::doc::world(d), [&](hm::MapClass *o) {
		if (auto solid = hm::solid::cast(o))
		{
			if (!tool_only_solid(solid, !playable))
				include(o);
		}
		else if (auto entity = hm::entity::cast(o); entity && hm::entity::is_point(entity)
		         && hm::entity::classname(entity) != "sky_camera")
			include(o);
		return true;
	});
	if (!std::isfinite(b.mins.x))
		throw mcp::ToolError("the map has no non-sky geometry or point entities to fit");
	return b;
}
json fit_schema(const char *description)
{
	return {{"description", description}, {"oneOf", json::array({vs::ids(""),
	                                                         vs::enumeration({"world"}, "No skybox shell/sky_camera.")})}};
}
json capture_options(const json &a)
{
	json out = a;
	if (va::str_or(a, "preset", "") == "overview")
	{
		for (auto [key, value] : std::initializer_list<std::pair<const char *, json>>{
		         {"fit", "world"}, {"mode", "textured_shaded"},
		         {"show_selection", false}, {"hide_tools", true}})
			if (!va::has(out, key))
				out[key] = value;
	}
	return out;
}
json camera_json(const view::View &v)
{
	auto c = view::camera_get(v);
	return {{"position", vec(c.pos)}, {"angles", json::array({c.pitch, view::qyaw_from_hammer_yaw(c.yaw), c.roll})},
	        {"fov", c.fov}, {"forward", vec(view::camera_forward(v))}};
}
json view2d_json(const view::View &v)
{
	auto c = view::view2d_get(v);
	return {{"view", view::kind_name(v.kind)}, {"index", v.index}, {"center", vec(c.center)}, {"zoom", c.zoom},
	        {"axes", {{"horizontal", c.ax_horz}, {"vertical", c.ax_vert}, {"depth", c.ax_third}}},
	        {"size", json::array({c.client_w, c.client_h})}, {"min_zoom", c.min_zoom}, {"max_zoom", 256}};
}
json view_json(const view::View &v)
{
	int w, h;
	view::client_size(v, w, h);
	json j{{"index", v.index}, {"type", view::kind_name(v.kind)}, {"size", json::array({w, h})}};
	if (v.kind == view::Kind::View3D)
	{
		j["camera"] = camera_json(v);
		j["render_mode"] = view::render_mode_name(view::render_mode(v));
	}
	else if (v.kind != view::Kind::Other)
	{
		auto c = view2d_json(v);
		j["center"] = c["center"];
		j["zoom"] = c["zoom"];
		j["axes"] = c["axes"];
	}
	return j;
}
view::View resolve(hm::MapDoc *d, const json &a, const char *fallback = "3d")
{
	return view::require(d, va::str_or(a, "view", fallback));
}
void set_camera(const view::View &v, const json &a)
{
	if (va::has(a, "angles") && va::has(a, "look_at"))
		throw mcp::ToolError("use angles or look_at, not both");
	auto c = view::camera_get(v);
	if (va::has(a, "position"))
		c.pos = vector_arg(a, "position");
	if (va::has(a, "angles"))
	{
		auto angles = vector_arg(a, "angles");
		if (angles.x < -90 || angles.x > 90)
			throw mcp::ToolError("angles pitch must be between -90 and 90 degrees");
		c.pitch = angles.x;
		c.yaw = view::hammer_yaw_from_qyaw(angles.y);
		c.roll = angles.z;
	}
	c.fov = number(a, "fov", c.fov);
	if (c.fov <= 1 || c.fov >= 179)
		throw mcp::ToolError("fov must be greater than 1 and less than 179 degrees");
	hm::Vec3 target{};
	if (va::has(a, "look_at"))
	{
		target = vector_arg(a, "look_at");
		if (length(sub(target, c.pos)) < 0.001f)
			throw mcp::ToolError("look_at must differ from the camera position");
	}
	view::camera_set(v, c);
	if (va::has(a, "look_at"))
		view::camera_look_at(v, target);
}
void frame_camera(const view::View &v, const Bounds &b, const json &a, int width, int height,
                  const std::vector<Bounds> &pieces = {})
{
	auto c = view::camera_get(v);
	const bool overview = va::str_or(a, "preset", "") == "overview";
	hm::Vec3 dir{1, 1, -0.7f};
	if (overview)
	{
		const auto extent = sub(b.maxs, b.mins);
		const bool long_x = extent.x >= extent.y;
		const bool horizontal_x = long_x == (width >= height);
		const float horizontal = std::cos(75.0f * kPi / 180);
		dir = horizontal_x ? hm::Vec3{0, horizontal, -std::sin(75.0f * kPi / 180)}
		                   : hm::Vec3{horizontal, 0, -std::sin(75.0f * kPi / 180)};
	}
	if (va::has(a, "direction"))
		dir = vector_arg(a, "direction");
	float len = length(dir);
	if (len < 0.00001f)
		throw mcp::ToolError("direction must be a non-zero viewing direction");
	dir = {dir.x / len, dir.y / len, dir.z / len};
	const float radius = std::max(1.0f, length(sub(b.maxs, b.mins)) / 2);
	const auto p = b.center();
	hm::Vec3 target = p;
	float distance;
	if (overview)
	{
		// Fit each object's projected corners rather than the union's imaginary
		// high outer corners: a tall prop near the center must not shrink the map.
		// Solve distance and lateral translation together, with 5% total margin.
		const float tan_h = std::tan(c.fov * kPi / 360) / 1.05f;
		const float tan_v = tan_h * float(height) / width;
		const float horizontal = std::hypot(dir.x, dir.y);
		const hm::Vec3 right = horizontal > 0.00001f ? hm::Vec3{-dir.y / horizontal, dir.x / horizontal, 0}
		                                               : hm::Vec3{1, 0, 0};
		const hm::Vec3 up{right.y * dir.z, -right.x * dir.z, right.x * dir.y - right.y * dir.x};
		float left = -INFINITY, right_edge = INFINITY, bottom = -INFINITY, top = INFINITY;
		float near_distance = c.near_clip;
		const auto parts = pieces.empty() ? std::span<const Bounds>(&b, 1) : std::span<const Bounds>(pieces);
		for (const Bounds &part : parts)
			for (float x : {part.mins.x, part.maxs.x})
				for (float y : {part.mins.y, part.maxs.y})
					for (float z : {part.mins.z, part.maxs.z})
					{
						const hm::Vec3 delta = sub({x, y, z}, p);
						const float depth = dot(delta, dir), r = dot(delta, right), u = dot(delta, up);
						left = std::max(left, r - tan_h * depth);
						right_edge = std::min(right_edge, r + tan_h * depth);
						bottom = std::max(bottom, u - tan_v * depth);
						top = std::min(top, u + tan_v * depth);
						near_distance = std::max(near_distance, c.near_clip - depth);
					}
		distance = number(a, "distance", std::max({(left - right_edge) / (2 * tan_h),
		                                         (bottom - top) / (2 * tan_v), near_distance}));
		const float r = (left + right_edge) / 2, u = (bottom + top) / 2;
		target = {p.x + right.x * r + up.x * u, p.y + right.y * r + up.y * u, p.z + right.z * r + up.z * u};
	}
	else
	{
		const float half_fov = std::atan(std::tan(c.fov * kPi / 360) * std::min(1.0f, float(height) / std::max(1, width)));
		distance = number(a, "distance", radius / std::sin(half_fov) * 1.1f);
	}
	if (distance <= 0)
		throw mcp::ToolError("distance must be positive");
	c.roll = 0; // Framing uses an upright basis; retained roll can displace a narrow-FOV target.
	c.pos = {target.x - dir.x * distance, target.y - dir.y * distance, target.z - dir.z * distance};
	c.far_clip = std::max(c.far_clip, distance + radius * 2);
	view::camera_set(v, c);
	view::camera_look_at(v, target);
}
json projected_fill(const view::View &v, const std::vector<Bounds> &parts, int width, int height)
{
	const auto c = view::camera_get(v);
	const auto forward = view::camera_forward(v);
	const float horizontal = std::hypot(forward.x, forward.y);
	const hm::Vec3 right = horizontal > 0.00001f ? hm::Vec3{-forward.y / horizontal, forward.x / horizontal, 0}
	                                           : hm::Vec3{1, 0, 0};
	const hm::Vec3 up{right.y * forward.z, -right.x * forward.z, right.x * forward.y - right.y * forward.x};
	const float tan_h = std::tan(c.fov * kPi / 360), tan_v = tan_h * float(height) / width;
	float xmin = INFINITY, xmax = -INFINITY, ymin = INFINITY, ymax = -INFINITY;
	for (const Bounds &part : parts)
		for (float x : {part.mins.x, part.maxs.x})
			for (float y : {part.mins.y, part.maxs.y})
				for (float z : {part.mins.z, part.maxs.z})
				{
					const auto delta = sub({x, y, z}, c.pos);
					const float depth = dot(delta, forward);
					const float px = dot(delta, right) / (depth * tan_h), py = dot(delta, up) / (depth * tan_v);
					xmin = std::min(xmin, px);
					xmax = std::max(xmax, px);
					ymin = std::min(ymin, py);
					ymax = std::max(ymax, py);
				}
	return json::array({(xmax - xmin) / 2, (ymax - ymin) / 2});
}
void set_2d(const view::View &v, hm::MapDoc *d, const json &a, int width, int height)
{
	auto c = view::view2d_get(v);
	if (va::has(a, "fit"))
	{
		if (va::has(a, "center") || va::has(a, "zoom"))
			throw mcp::ToolError("fit cannot be combined with center or zoom");
		auto b = fit_bounds(d, a["fit"], va::str_or(a, "preset", "") == "overview");
		c.center = b.center();
		auto extent = sub(b.maxs, b.mins);
		float eh = (&extent.x)[c.ax_horz], ev = (&extent.x)[c.ax_vert];
		c.zoom = std::min(width / std::max(1.0f, eh), height / std::max(1.0f, ev)) / 1.1f;
	}
	else
	{
		if (va::has(a, "center"))
			c.center = vector_arg(a, "center");
		c.zoom = number(a, "zoom", c.zoom);
		if (c.zoom <= 0)
			throw mcp::ToolError("zoom must be positive (pixels per world unit)");
	}
	view::view2d_set(v, c.center, c.zoom);
}

// Capture overrides are transactional, including exceptional exits from the renderer/encoder.
struct SavedView
{
	view::View v;
	view::Camera camera{};
	view::RenderMode mode{};
	view::View2D ortho{};
	explicit SavedView(view::View value) : v(value)
	{
		if (v.kind == view::Kind::View3D)
		{
			camera = view::camera_get(v);
			mode = view::render_mode(v);
		}
		else
			ortho = view::view2d_get(v);
	}
	~SavedView()
	{
		try
		{
			if (v.kind == view::Kind::View3D)
			{
				view::camera_set(v, camera);
				if (mode != view::render_mode(v))
					view::set_render_mode(v, mode);
			}
			else
				view::view2d_set(v, ortho.center, ortho.zoom);
			view::update(v);
		}
		catch (const std::exception &e)
		{
			hlog::error("restoring capture view failed: {}", e.what());
		}
	}
};
struct SavedSelection
{
	hm::MapDoc *doc = nullptr;
	std::vector<hm::MapClass *> objects;
	std::vector<hm::MapFace *> faces;
	SavedSelection(hm::MapDoc *d, bool hide)
	{
		if (hide)
		{
			doc = d;
			objects = hm::sel::objects(d);
			faces = hm::sel::faces(d);
			hm::sel::clear(d);
			hm::sel::set_faces(d, {});
		}
	}
	~SavedSelection()
	{
		if (doc)
		{
			hm::sel::set(doc, objects);
			hm::sel::set_faces(doc, faces);
		}
	}
};

struct Shot
{
	view::Image image;
	json metadata;
};
Shot capture(hm::MapDoc *d, const view::View &v, const json &a, int w, int h)
{
	SavedView saved(v);
	view::CaptureOptions render;
	render.model_distance = number(a, "model_distance", 100000);
	if (render.model_distance <= 0 || render.model_distance > 10000000)
		throw mcp::ToolError("model_distance must be greater than 0 and at most 10000000 world units");
	render.hide_tools = va::boolean_or(a, "hide_tools", false);
	render.hide_helpers = va::boolean_or(a, "hide_helpers", false);
	render.hide_entities = va::boolean_or(a, "hide_entities", false);
	json fitted;
	json fill;
	if (v.kind == view::Kind::View3D)
	{
		if (va::has(a, "center") || va::has(a, "zoom"))
			throw mcp::ToolError("center and zoom apply only to 2D views; use position/angles/look_at/fov for 3D");
		set_camera(v, a);
		auto camera = view::camera_get(v);
		camera.far_clip = std::max({camera.far_clip, 200000.0f, render.model_distance * 2});
		view::camera_set(v, camera);
		if (va::has(a, "fit"))
		{
			if (va::has(a, "position") || va::has(a, "angles") || va::has(a, "look_at"))
				throw mcp::ToolError("3D fit cannot be combined with position, angles or look_at");
			const bool overview = va::str_or(a, "preset", "") == "overview";
			std::vector<Bounds> pieces;
			auto b = fit_bounds(d, a["fit"], overview, overview ? &pieces : nullptr);
			frame_camera(v, b, a, w, h, pieces);
			fitted = {{"mins", vec(b.mins)}, {"maxs", vec(b.maxs)}};
			if (overview && va::str_or(a, "detail", "summary") == "full")
				fill = projected_fill(v, pieces, w, h);
		}
		// Shaded by default: flat-lit textured renders hide depth from whoever looks at the capture.
		auto mode = view::parse_render_mode(va::str_or(a, "mode", "textured_shaded"));
		if (mode != view::render_mode(v))
			view::set_render_mode(v, mode);
	}
	else
	{
		for (const char *key : {"position", "angles", "look_at", "fov"})
			if (va::has(a, key))
				throw mcp::ToolError(std::format("{} applies only to 3D captures", key));
		if (va::has(a, "mode") && va::str(a, "mode") != "wireframe")
			throw mcp::ToolError("2D views support only wireframe mode");
		set_2d(v, d, a, w, h);
	}
	Shot shot;
	shot.metadata = va::str_or(a, "detail", "summary") == "full" ? view_json(v) : json{{"view", view::kind_name(v.kind)}};
	if (!fitted.is_null() && va::str_or(a, "detail", "summary") == "full")
		shot.metadata["fit_bounds"] = fitted;
	if (!fill.is_null())
		shot.metadata["fit_fill"] = fill;
	shot.image = view::capture(v, w, h, render);
	shot.metadata["width"] = shot.image.width;
	shot.metadata["height"] = shot.image.height;
	return shot;
}

std::string format(const json &a)
{
	auto f = va::str_or(a, "format", "png");
	if (f != "png" && f != "jpeg")
		throw mcp::ToolError("format must be png or jpeg");
	return f;
}
int quality_arg(const json &a)
{
	int64_t quality = va::integer_or(a, "quality", 90);
	if (quality < 1 || quality > 100)
		throw mcp::ToolError("quality must be between 1 and 100");
	return static_cast<int>(quality);
}
void append_image(mcp::Result &r, const view::Image &img, const std::string &f, int quality)
{
	auto bytes = f == "png" ? util::encode_png(img.rgb.data(), img.width, img.height, 3, img.width * 3)
	                        : util::encode_jpeg(img.rgb.data(), img.width, img.height, 3, img.width * 3, quality);
	if (bytes.empty())
		throw mcp::ToolError("image encoding failed");
	r.image(bytes, f == "png" ? "image/png" : "image/jpeg");
}
int dimension(const json &a, const char *key, int fallback)
{
	int64_t n = va::integer_or(a, key, fallback);
	int width, height;
	view::max_capture_size(width, height);
	const int limit = std::min(width, height);
	if (n < 16 || n > limit)
		throw mcp::ToolError(std::format("{} is out of range (16 .. {} pixels, the render target limit)", key, limit));
	return static_cast<int>(n);
}
json selector() { return vs::string("3d (default), top/front/side/index."); }
json modes()
{
	return vs::enumeration({"wireframe", "flat", "textured", "textured_shaded", "lightmap_grid", "smoothing_groups", "lighting_preview"},
	                       "2D=wireframe.");
}
void add(const char *name, const char *description, json schema, mcp::Handler handler, bool read_only = false)
{
	mcp::Tool t;
	t.name = name;
	t.description = description;
	t.input_schema = std::move(schema);
	t.handler = std::move(handler);
	t.read_only = read_only;
	mcp::register_tool(std::move(t));
}
void register_view_tools()
{
	add("views_list", "View indices and capture limits.",
	    vs::object({{"detail", vs::enumeration({"summary", "full"}, "full=state; default summary.")}}), [](const json &a) {
		json out = json::array();
		bool full = va::str_or(a, "detail", "summary") == "full";
		for (auto &v : view::list(hm::doc::require()))
		{
			int w, h;
			view::client_size(v, w, h);
			auto j = full ? view_json(v) : json{{"index", v.index}, {"type", view::kind_name(v.kind)}, {"size", json::array({w, h})}};
			if (!full && v.kind == view::Kind::View3D)
				j["render_mode"] = view::render_mode_name(view::render_mode(v));
			out.push_back(std::move(j));
		}
		int w, h;
		view::max_capture_size(w, h);
		return mcp::Result().json({{"views", out}, {"max_capture_size", json::array({w, h})}});
	}, true);
	add("camera_get", "Source angles [pitch down+,yaw CCW from +X,roll] degrees; horizontal FOV.",
	    vs::object({{"view", selector()}}), [](const json &a) { return mcp::Result().json(camera_json(resolve(hm::doc::require(), a))); }, true);
	add("camera_set", "Retains omitted fields.",
	    vs::object({{"view", selector()}, {"position", vs::vec3("")},
	                {"angles", vs::vec3("Degrees [pitch down+,yaw CCW from +X,roll]; not look_at.")},
	                {"look_at", vs::vec3("")}, {"fov", vs::number("Horizontal degrees.")}}),
	    [](const json &a) {
		auto v = resolve(hm::doc::require(), a);
		set_camera(v, a);
		view::update(v);
		return mcp::Result().json(camera_json(v));
	});
	add("camera_look_at", "ids XOR point; no selection fallback.",
	    vs::object({{"view", selector()}, {"ids", vs::ids("")},
	                {"point", vs::vec3("")},
	                {"distance", vs::number("Default bounds-fit/point:256.")},
	                {"direction", vs::vec3("Camera->target; default [1,1,-.7].")}}),
	    [](const json &a) {
		auto d = hm::doc::require();
		auto v = resolve(d, a);
		if (va::has(a, "ids") == va::has(a, "point"))
			throw mcp::ToolError("provide exactly one of ids or point");
		Bounds b;
		json opts = a;
		if (va::has(a, "ids"))
			b = bounds(d, va::ids(a, "ids"));
		else
		{
			b.mins = b.maxs = vector_arg(a, "point");
			if (!va::has(a, "distance"))
				opts["distance"] = 256;
		}
		int w, h;
		view::client_size(v, w, h);
		frame_camera(v, b, opts, w, h);
		view::update(v);
		return mcp::Result().json(camera_json(v));
	});
	add("view2d_get", "Zoom=pixels/unit; axes 0=X,1=Y,2=Z.",
	    vs::object({{"view", selector()}}, {"view"}), [](const json &a) { return mcp::Result().json(view2d_json(resolve(hm::doc::require(), a))); }, true);
	add("view2d_set", "Retains depth; clamps zoom.",
	    vs::object({{"view", selector()}, {"center", vs::vec3("")},
	                {"zoom", vs::number(">0 pixels/unit.")},
	                {"fit", fit_schema("10% margin; not center/zoom.")}}, {"view"}),
	    [](const json &a) {
		auto d = hm::doc::require();
		auto v = resolve(d, a);
		int w, h;
		view::client_size(v, w, h);
		set_2d(v, d, a, w, h);
		view::update(v);
		return mcp::Result().json(view2d_json(v));
	});
	add("view_set_render_mode", "3D only.", vs::object({{"view", selector()}, {"mode", modes()}}, {"mode"}),
	    [](const json &a) {
		auto v = resolve(hm::doc::require(), a);
		view::set_render_mode(v, view::parse_render_mode(va::str(a, "mode")));
		view::update(v);
		return mcp::Result().json({{"view", view::kind_name(v.kind)}, {"render_mode", view::render_mode_name(view::render_mode(v))}});
	});
	add("view_capture", "Restores overrides. GPU cap: views_list; default 800x500 PNG, 3D mode textured_shaded.",
	    vs::object({{"view", selector()}, {"preset", vs::enumeration({"overview"}, "Non-tool fit; pitch 75deg/cardinal long-axis; tools/selection hidden. Options override.")},
	                {"mode", modes()}, {"width", vs::integer("")},
	                {"height", vs::integer("")},
	                {"format", vs::enumeration({"png", "jpeg"}, "")},
	                {"quality", vs::integer("JPEG; default 90.")},
	                {"position", vs::vec3("")},
	                {"angles", vs::vec3("Degrees [pitch down+,yaw CCW from +X,roll]; not look_at.")},
	                {"look_at", vs::vec3("")},
	                {"fov", vs::number("Horizontal degrees.")},
	                {"center", vs::vec3("")}, {"zoom", vs::number("Pixels/unit.")},
	                {"fit", fit_schema("Not position/angles/look_at (3D) or center/zoom (2D).")},
	                {"distance", vs::number("3D fit >0.")}, {"direction", vs::vec3("Camera->target; default [1,1,-.7].")},
	                {"model_distance", vs::number("Default 100000 world units.")},
	                {"hide_tools", mcp::schema::boolean("tools/* faces; default false.")},
	                {"hide_helpers", mcp::schema::boolean("3D editor helpers/icons/boxes; retains entity models. Default false.")},
	                {"hide_entities", mcp::schema::boolean("All 3D entity rendering, including props; default false.")},
	                {"detail", vs::enumeration({"summary", "full"}, "full=state; default summary.")},
	                {"show_selection", mcp::schema::boolean("Default true.")}}),
	    [](const json &input) {
		const json a = capture_options(input);
		const auto encoding = format(a);
		const int quality = quality_arg(a);
		auto d = hm::doc::require();
		auto v = resolve(d, a);
		int w = dimension(a, "width", 800), h = dimension(a, "height", 500);
		SavedSelection selection(d, !va::boolean_or(a, "show_selection", true));
		auto shot = capture(d, v, a, w, h);
		shot.metadata["format"] = encoding;
		mcp::Result r;
		r.json(shot.metadata);
		append_image(r, shot.image, encoding, quality);
		return r;
	}, true);
	add("view_capture_all", "2x2 [3D,top;front,side] or four images. Restores overrides. Default 800x500 PNG, 3D mode textured_shaded; per-panel GPU cap: views_list.",
	    vs::object({{"width", vs::integer("")},
	                {"height", vs::integer("")},
	                {"composite", mcp::schema::boolean("Default true.")},
	                {"mode", modes()}, {"format", vs::enumeration({"png", "jpeg"}, "")},
	                {"quality", vs::integer("JPEG; default 90.")},
	                {"preset", vs::enumeration({"overview"}, "Non-tool fit; pitch 75deg/cardinal long-axis; tools/selection hidden. Options override.")},
	                {"model_distance", vs::number("Default 100000 world units.")},
	                {"hide_tools", mcp::schema::boolean("tools/* faces; default false.")},
	                {"hide_helpers", mcp::schema::boolean("3D editor helpers/icons/boxes; retains entity models. Default false.")},
	                {"hide_entities", mcp::schema::boolean("All 3D entity rendering, including props; default false.")},
	                {"detail", vs::enumeration({"summary", "full"}, "full=state; default summary.")},
	                {"fit", fit_schema("")},
	                {"direction", vs::vec3("Camera->target; default [1,1,-.7].")},
	                {"show_selection", mcp::schema::boolean("Default true.")}}),
	    [](const json &input) {
		const json a = capture_options(input);
		const auto encoding = format(a);
		const int quality = quality_arg(a);
		auto d = hm::doc::require();
		bool composite = va::boolean_or(a, "composite", true);
		int w = dimension(a, "width", 800), h = dimension(a, "height", 500);
		if (composite && (w < 32 || h < 32))
			throw mcp::ToolError("composite width and height must be at least 32 pixels");
		SavedSelection selection(d, !va::boolean_or(a, "show_selection", true));
		std::vector<Shot> shots;
		json panels = json::array();
		int i = 0;
		for (const char *name : {"3d", "top", "front", "side"})
		{
			int x = composite && (i % 2) ? w / 2 : 0, y = composite && (i / 2) ? h / 2 : 0;
			int pw = composite ? ((i % 2) ? w - w / 2 : w / 2) : w;
			int ph = composite ? ((i / 2) ? h - h / 2 : h / 2) : h;
			json opts = a;
			if (i != 0)
				opts.erase("mode");
			auto shot = capture(d, view::require(d, name), opts, pw, ph);
			shot.metadata["rect"] = json::array({x, y, pw, ph});
			panels.push_back(shot.metadata);
			shots.push_back(std::move(shot));
			++i;
		}
		mcp::Result r;
		r.json({{"width", w}, {"height", h}, {"format", encoding}, {"composite", composite}, {"panels", panels}});
		if (composite)
		{
			view::Image img{w, h, std::vector<uint8_t>(static_cast<size_t>(w) * h * 3)};
			for (size_t n = 0; n < shots.size(); ++n)
			{
				auto &s = shots[n].image;
				int x = panels[n]["rect"][0], y = panels[n]["rect"][1];
				for (int row = 0; row < s.height; ++row)
					std::memcpy(img.rgb.data() + (static_cast<size_t>(y + row) * w + x) * 3,
					            s.rgb.data() + static_cast<size_t>(row) * s.width * 3, static_cast<size_t>(s.width) * 3);
			}
			append_image(r, img, encoding, quality);
		}
		else
			for (auto &s : shots)
				append_image(r, s.image, encoding, quality);
		return r;
	}, true);
	add("views_center_on_selection", "ids XOR point; default selection/tool bounds.",
	    vs::object({{"ids", vs::ids("")}, {"point", vs::vec3("")}}),
	    [](const json &a) {
		auto d = hm::doc::require();
		if (va::has(a, "ids") && va::has(a, "point"))
			throw mcp::ToolError("provide ids or point, not both");
		hm::Vec3 p = va::has(a, "ids") ? bounds(d, va::ids(a, "ids")).center()
		                                  : va::has(a, "point") ? vector_arg(a, "point") : view::best_visible_point(d);
		view::center_all_views(d, p);
		return mcp::Result().json({{"point", vec(p)}});
	});
}
HMCP_REGISTER_TOOLS(register_view_tools);
} // namespace
