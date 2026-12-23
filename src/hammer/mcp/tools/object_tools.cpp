#include "mcp/prelude.h"

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "Options.h"

#include "mcp/core.h"
#include "mcp/tools.h"
#include "mcp/tools/object_helpers.h"

namespace
{
using mcp::json;
using mcp::ToolError;
using namespace hm;
namespace helpers = object_tools;

json face_json(MapFace *face, MapSolid *solid, int index)
{
	Vec3 normal;
	float distance;
	face::plane(face, normal, distance);
	auto texture = face::tex(face);
	json points = json::array();
	for (auto point : face::points(face))
		points.push_back(helpers::vector_json(point));
	return {
	    {"id", face::id(face)},
	    {"solid", obj::id(solid)},
	    {"index", index},
	    {"normal", helpers::vector_json(normal)},
	    {"plane", {{"normal", helpers::vector_json(normal)}, {"distance", distance}}},
	    {"points", std::move(points)},
	    {"material", texture.material},
	    {"uaxis", json::array({texture.uaxis[0], texture.uaxis[1], texture.uaxis[2], texture.uaxis[3]})},
	    {"vaxis", json::array({texture.vaxis[0], texture.vaxis[1], texture.vaxis[2], texture.vaxis[3]})},
	    {"shift", json::array({texture.uaxis[3], texture.vaxis[3]})},
	    {"scale", json::array({texture.scale[0], texture.scale[1]})},
	    {"rotation", texture.rotation},
	    {"lightmap_scale", texture.lightmap_scale},
	    {"smoothing_groups", texture.smoothing_groups},
	    {"displacement", face::has_displacement(face)},
	};
}

json object_json(MapClass *object, bool full)
{
	json result = helpers::summary(object);
	if (!full)
		return result;
	result["children"] = helpers::ids_json(obj::children(object));
	if (auto *solid = solid::cast(object))
	{
		json faces = json::array();
		for (int index = 0; index < solid::face_count(solid); ++index)
			faces.push_back(face_json(solid::face(solid, index), solid, index));
		result["faces"] = std::move(faces);
	}
	if (auto *entity = entity::cast(object))
	{
		json keys = json::object();
		for (const auto &[key, value] : entity::keyvalues(entity))
			keys[key] = value;
		result["keys"] = std::move(keys);
		result["origin"] = helpers::vector_json(entity::origin(entity));
		result["point"] = entity::is_point(entity);
	}
	return result;
}

// QAngle rotation: yaw about world Z, pitch about Y, roll about X; applied as Rz * Ry * Rx.
void euler_rotation(double rotation[3][3], double pitch, double yaw, double roll)
{
	constexpr double radians = 3.14159265358979323846 / 180.0;
	double cp = std::cos(pitch * radians), sp = std::sin(pitch * radians);
	double cy = std::cos(yaw * radians), sy = std::sin(yaw * radians);
	double cr = std::cos(roll * radians), sr = std::sin(roll * radians);
	rotation[0][0] = cy * cp;
	rotation[0][1] = cy * sp * sr - sy * cr;
	rotation[0][2] = cy * sp * cr + sy * sr;
	rotation[1][0] = sy * cp;
	rotation[1][1] = sy * sp * sr + cy * cr;
	rotation[1][2] = sy * sp * cr - cy * sr;
	rotation[2][0] = -sp;
	rotation[2][1] = cp * sr;
	rotation[2][2] = cp * cr;
}

double finite_number(const json &args, const char *key, double fallback = 0)
{
	double value = mcp::args::num_or(args, key, fallback);
	if (!std::isfinite(value))
		throw ToolError(std::string("argument '") + key + "' must be finite");
	return value;
}

void axis_rotation(double rotation[3][3], const json &args)
{
	if (!mcp::args::has(args, "axis") || !mcp::args::has(args, "angle"))
		throw ToolError("axis-angle rotation requires both 'axis:[x,y,z]' and 'angle' in degrees");
	Vec3 axis = helpers::vector_arg(args, "axis");
	double length = std::sqrt(static_cast<double>(axis.x) * axis.x + static_cast<double>(axis.y) * axis.y + static_cast<double>(axis.z) * axis.z);
	if (length == 0)
		throw ToolError("rotation 'axis' must not be the zero vector");
	double x = axis.x / length, y = axis.y / length, z = axis.z / length;
	double angle = finite_number(args, "angle") * (3.14159265358979323846 / 180.0);
	double c = std::cos(angle), s = std::sin(angle), t = 1 - c;
	rotation[0][0] = t*x*x + c;   rotation[0][1] = t*x*y - s*z; rotation[0][2] = t*x*z + s*y;
	rotation[1][0] = t*x*y + s*z; rotation[1][1] = t*y*y + c;   rotation[1][2] = t*y*z - s*x;
	rotation[2][0] = t*x*z - s*y; rotation[2][1] = t*y*z + s*x; rotation[2][2] = t*z*z + c;
}

void transform_matrix(float matrix[4][4], const json &args, const std::vector<MapClass *> &objects)
{
	bool has_rotation = mcp::args::has(args, "rotate");
	bool has_axis = mcp::args::has(args, "axis") || mcp::args::has(args, "angle");
	if (has_rotation && has_axis)
		throw ToolError("use 'rotate' or root-level 'axis' and 'angle', not both");
	if (!has_rotation && !has_axis && !mcp::args::has(args, "translate") && !mcp::args::has(args, "scale"))
		throw ToolError("provide at least one of 'translate', 'rotate', 'axis'+'angle', or 'scale'");
	Vec3 translate{};
	if (mcp::args::has(args, "translate")) translate = helpers::vector_arg(args, "translate");
	Vec3 scale{1, 1, 1};
	if (mcp::args::has(args, "scale"))
	{
		if (args.at("scale").is_number())
		{
			double value = finite_number(args, "scale");
			scale = {static_cast<float>(value), static_cast<float>(value), static_cast<float>(value)};
		}
		else scale = helpers::vector_arg(args, "scale");
		if (!std::isfinite(scale.x) || !std::isfinite(scale.y) || !std::isfinite(scale.z) || scale.x == 0 || scale.y == 0 || scale.z == 0)
			throw ToolError("'scale' must contain finite, nonzero factors");
	}
	double rotation[3][3] = {{1,0,0}, {0,1,0}, {0,0,1}};
	if (has_axis) axis_rotation(rotation, args);
	if (has_rotation)
	{
		const auto &rotate = args.at("rotate");
		if (rotate.is_array())
		{
			Vec3 angles = helpers::vector_arg(args, "rotate");
			euler_rotation(rotation, angles.x, angles.y, angles.z);
		}
		else if (rotate.is_object())
		{
			if (mcp::args::has(rotate, "axis") || mcp::args::has(rotate, "angle"))
			{
				if (mcp::args::has(rotate, "pitch") || mcp::args::has(rotate, "yaw") || mcp::args::has(rotate, "roll"))
					throw ToolError("'rotate' must use pitch/yaw/roll or axis/angle, not both");
				axis_rotation(rotation, rotate);
			}
			else
			{
				if (!mcp::args::has(rotate, "pitch") && !mcp::args::has(rotate, "yaw") && !mcp::args::has(rotate, "roll"))
					throw ToolError("'rotate' must contain pitch/yaw/roll or axis/angle");
				euler_rotation(rotation, finite_number(rotate, "pitch"), finite_number(rotate, "yaw"), finite_number(rotate, "roll"));
			}
		}
		else throw ToolError("'rotate' must be [pitch,yaw,roll], {pitch,yaw,roll}, or {axis:[x,y,z],angle:degrees}");
	}
	Vec3 pivot{};
	if (mcp::args::has(args, "pivot") && args.at("pivot").is_array())
	{
		if (mcp::args::has(args, "point")) throw ToolError("use a vector 'pivot' or 'pivot:point' with 'point', not both");
		pivot = helpers::vector_arg(args, "pivot");
	}
	else
	{
		std::string mode = mcp::args::str_or(args, "pivot", "center");
		if (mode == "center")
		{
			auto box = helpers::combined_bounds(objects);
			pivot = {(box->mins.x + box->maxs.x) * 0.5f, (box->mins.y + box->maxs.y) * 0.5f, (box->mins.z + box->maxs.z) * 0.5f};
		}
		else if (mode == "point") pivot = helpers::vector_arg(args, "point");
		else if (mode != "origin") throw ToolError("'pivot' must be center, origin, point, or [x,y,z]");
		if (mode != "point" && mcp::args::has(args, "point")) throw ToolError("'point' requires 'pivot:point'");
	}
	const double factors[3] = {scale.x, scale.y, scale.z};
	const double center[3] = {pivot.x, pivot.y, pivot.z};
	const double translation[3] = {translate.x, translate.y, translate.z};
	for (int row = 0; row < 3; ++row)
	{
		double shift = center[row] + translation[row];
		for (int col = 0; col < 3; ++col)
		{
			double value = rotation[row][col] * factors[col];
			matrix[row][col] = static_cast<float>(value);
			shift -= value * center[col];
		}
		if (!std::isfinite(shift) || std::abs(shift) > std::numeric_limits<float>::max())
			throw ToolError("transform exceeds finite world coordinates");
		matrix[row][3] = static_cast<float>(shift);
	}
	matrix[3][0] = matrix[3][1] = matrix[3][2] = 0;
	matrix[3][3] = 1;
}

class TextureLockScope
{
public:
	explicit TextureLockScope(const json &args)
	{
		if (mcp::args::has(args, "texture_lock"))
		{
			bool enabled = mcp::args::boolean_or(args, "texture_lock", true);
			m_value = &Options.general.bLockingTextures;
			m_previous = *m_value;
			*m_value = enabled ? 1 : 0;
		}
	}
	~TextureLockScope() { if (m_value) *m_value = m_previous; }
	TextureLockScope(const TextureLockScope &) = delete;
	TextureLockScope &operator=(const TextureLockScope &) = delete;
private:
	BOOL *m_value = nullptr;
	BOOL m_previous = FALSE;
};

json rotation_schema()
{
	auto euler = mcp::schema::object({
	    {"pitch", mcp::schema::number("")},
	    {"yaw", mcp::schema::number("")},
	    {"roll", mcp::schema::number("")},
	});
	auto axis = mcp::schema::object({
	    {"axis", mcp::schema::vec3("")},
	    {"angle", mcp::schema::number("")},
	}, {"axis", "angle"});
	return {{"oneOf", json::array({mcp::schema::vec3(""), euler, axis})},
	        {"description", "Degrees [pitch,yaw,roll]/named(0); yaw(Z)*pitch(Y)*roll(X); axis-angle: right-handed, auto-normalized nonzero axis."}};
}

void register_object_tools()
{
	{
		mcp::Tool tool;
		tool.name = "objects_list";
		tool.description = "AND filters.";
		tool.input_schema = helpers::filter_schema();
		tool.input_schema["properties"]["fields"] = mcp::schema::array(mcp::schema::enumeration({"class", "parent", "bounds", "visible", "visgroups", "name"}, ""), "");
		tool.read_only = true;
		tool.handler = [](const json &args) {
			auto matches = helpers::find(doc::require(), args);
			json objects = json::array();
			for (auto *object : matches.objects)
			{
				json item = {{"id", obj::id(object)}, {"kind", kind_name(obj::kind(object))}};
				if (auto *entity = entity::cast(object))
				{
					item["classname"] = entity::classname(entity);
					for (const char *key : {"targetname", "model"})
						if (auto value = entity::get(entity, key); value && !value->empty()) item[key] = *value;
				}
				if (args.contains("fields") && !args["fields"].empty())
				{
					auto summary = helpers::summary(object);
					for (const auto &field : args["fields"])
						if (summary.contains(field.get<std::string>())) item[field.get<std::string>()] = summary.at(field.get<std::string>());
				}
				objects.push_back(std::move(item));
			}
			return mcp::Result().json({{"objects", std::move(objects)}, {"total", matches.total}, {"offset", matches.offset}, {"truncated", matches.offset + matches.objects.size() < matches.total}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "object_get";
		tool.description = "detail:'full' for geometry/UVs/keys.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("")},
		    {"detail", mcp::schema::enumeration({"summary", "full"}, "Default summary.")},
		}, {"ids"});
		tool.read_only = true;
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			std::string detail = mcp::args::str_or(args, "detail", "summary");
			if (detail != "summary" && detail != "full") throw ToolError("'detail' must be summary or full");
			json objects = json::array();
			for (int id : mcp::args::ids(args, "ids")) objects.push_back(object_json(obj::require_by_id(doc, id), detail == "full"));
			return mcp::Result().json({{"objects", std::move(objects)}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "objects_delete";
		tool.description = "No world/helpers; default selection.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("")},
		    {"selection", mcp::schema::boolean("")},
		});
		tool.destructive = true;
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			auto objects = helpers::resolve(doc, args);
			auto ids = helpers::ids_json(objects);
			doc::delete_objects(doc, objects);
			return mcp::Result().json({{"ids", ids}, {"deleted", objects.size()}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "objects_transform";
		tool.description = "Scale->rotate at pivot->world translate; default selection.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("")},
		    {"selection", mcp::schema::boolean("")},
		    {"translate", mcp::schema::vec3("")},
		    {"rotate", rotation_schema()},
		    {"axis", mcp::schema::vec3("Nonzero +angle; not rotate.")},
		    {"angle", mcp::schema::number("Degrees")},
		    {"scale", {{"oneOf", json::array({mcp::schema::number(""), mcp::schema::vec3("")})}, {"description", "Nonzero; negatives mirror."}}},
		    {"pivot", {{"oneOf", json::array({mcp::schema::enumeration({"center", "origin", "point"}, ""), mcp::schema::vec3("")})}, {"description", "World vector or center=combined bounds center(default), origin=[0,0,0], point=point field."}}},
		    {"point", mcp::schema::vec3("")},
		    {"texture_lock", mcp::schema::boolean("Temporary override.")},
		});
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			auto objects = helpers::resolve(doc, args);
			float matrix[4][4];
			transform_matrix(matrix, args, objects);
			TextureLockScope lock(args);
			Undo undo(doc, "Transform Objects");
			for (auto *object : objects) undo.keep(object);
			for (auto *object : objects)
			{
				obj::transform(object, matrix);
				doc::update_object(doc, object);
			}
			doc::set_modified(doc);
			doc::update_all_views(doc, MAPVIEW_UPDATE_OBJECTS | MAPVIEW_UPDATE_SELECTION);
			return mcp::Result().json({{"ids", helpers::ids_json(objects)}, {"count", objects.size()}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "objects_duplicate";
		tool.description = "Fresh ids; copies selected; default selection.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("")},
		    {"selection", mcp::schema::boolean("")},
		    {"offset", mcp::schema::vec3("World units.")},
		});
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			auto objects = helpers::resolve(doc, args);
			vmf::InsertOptions options;
			if (mcp::args::has(args, "offset")) options.offset = helpers::vector_arg(args, "offset");
			options.undo_name = "Duplicate Objects";
			auto copies = vmf::insert(doc, vmf::serialize(doc, objects), options);
			return mcp::Result().json({{"ids", helpers::ids_json(copies)}, {"count", copies.size()}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "vmf_export";
		tool.description = "VMF; default selection. Document settings: map_save.";
		tool.input_schema = mcp::schema::object({
		    {"ids", mcp::schema::ids("Not selection/all.")},
		    {"selection", mcp::schema::boolean("")},
		    {"all", mcp::schema::boolean("Worldspawn + hidden objects.")},
		});
		tool.read_only = true;
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			bool all = mcp::args::boolean_or(args, "all", false);
			std::vector<MapClass *> objects;
			if (all)
			{
				if (mcp::args::has(args, "ids") || mcp::args::boolean_or(args, "selection", false))
					throw ToolError("pass only one of 'ids', 'selection:true' or 'all:true'");
				for (auto *object : obj::children(doc::world(doc)))
					if (helpers::editable_kind(object)) objects.push_back(object);
			}
			else objects = helpers::resolve(doc, args, true);
			std::string text = all ? vmf::serialize(doc, {doc::world(doc)}) : vmf::serialize(doc, objects);
			return mcp::Result().json({{"ids", helpers::ids_json(objects)}, {"vmf", std::move(text)}});
		};
		mcp::register_tool(std::move(tool));
	}
	{
		mcp::Tool tool;
		tool.name = "vmf_insert";
		tool.description = "VMF fragments/full maps; ignores settings.";
		tool.input_schema = mcp::schema::object({
		    {"vmf", mcp::schema::string("")},
		    {"offset", mcp::schema::vec3("World-space root offset.")},
		    {"parent_id", mcp::schema::integer("Default world; entity/group; entities: solids only.")},
		    {"keep_ids", mcp::schema::boolean("Unused object/face ids retained; collisions remapped.")},
		    {"select", mcp::schema::boolean("Replace; default true.")},
		}, {"vmf"});
		tool.handler = [](const json &args) {
			auto *doc = doc::require();
			vmf::InsertOptions options;
			if (mcp::args::has(args, "offset")) options.offset = helpers::vector_arg(args, "offset");
			if (mcp::args::has(args, "parent_id"))
				options.parent = obj::require_by_id(doc, static_cast<int>(mcp::args::integer(args, "parent_id")));
			options.keep_ids = mcp::args::boolean_or(args, "keep_ids", false);
			options.select = mcp::args::boolean_or(args, "select", true);
			auto objects = vmf::insert(doc, mcp::args::str(args, "vmf"), options);
			return mcp::Result().json({{"ids", helpers::ids_json(objects)}, {"count", objects.size()}});
		};
		mcp::register_tool(std::move(tool));
	}
}
} // namespace

HMCP_REGISTER_TOOLS(register_object_tools);
