#include "mcp/prelude.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <set>
#include <string_view>

#include "hammer.h"
#include "filesystem.h"
#include "datacache/imdlcache.h"
#include "istudiorender.h"
#include "material.h"
#include "materialsystem/itexture.h"
#include "mathlib/mathlib.h"
#include "mathlib/vmatrix.h"
#include "tier1/KeyValues.h"
#include "mcp/models.h"
#include "mcp/views.h"
#include "mcp/entities.h"
#include "mcp/tools.h"
#include "mcp/image.h"

namespace hm::model
{
namespace
{
std::string lower(std::string s)
{
	for (char &c : s)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

std::string relative_path(std::string s)
{
	std::replace(s.begin(), s.end(), '\\', '/');
	if (s.empty() || s.front() == '/' || s.find(':') != std::string::npos || s.find_first_of("*?\"<>") != std::string::npos)
		throw mcp::ToolError("model paths must be relative to the game's models folder (use model_search)");
	std::string out;
	size_t begin = 0;
	while (begin < s.size())
	{
		size_t end = s.find('/', begin);
		if (end == std::string::npos)
			end = s.size();
		std::string_view part(s.data() + begin, end - begin);
		if (part == "..")
			throw mcp::ToolError("model paths cannot contain '..'");
		if (!part.empty() && part != ".")
		{
			if (!out.empty())
				out += '/';
			out.append(part);
		}
		begin = end + 1;
	}
	return lower(std::move(out));
}

IFileSystem *filesystem()
{
	auto *fs = g_pFullFileSystem;
	if (!fs)
		throw mcp::ToolError("Hammer's game filesystem is not initialized");
	return fs;
}

IMDLCache *model_cache()
{
	auto *cache = g_pMDLCache;
	if (!cache)
		throw mcp::ToolError("Hammer's MDLCache004 interface is unavailable");
	return cache;
}

struct CacheLock
{
	IMDLCache *cache;
	explicit CacheLock(IMDLCache *c) : cache(c) { cache->BeginLock(); }
	~CacheLock() { cache->EndLock(); }
};

struct ModelHandle
{
	IMDLCache *cache;
	MDLHandle_t handle;
	ModelHandle(IMDLCache *c, const std::string &name) : cache(c), handle(c->FindMDL(name.c_str()))
	{
		if (handle == MDLHANDLE_INVALID)
			throw mcp::ToolError(std::format("could not load model '{}'", name));
	}
	~ModelHandle() { cache->Release(handle); }
};

studiohdr_t *studio_header(ModelHandle &mdl, const std::string &name)
{
	studiohdr_t *hdr = mdl.cache->GetStudioHdr(mdl.handle);
	if (!hdr || mdl.cache->IsErrorModel(mdl.handle))
		throw mcp::ToolError(std::format("Hammer could not load '{}'; check the model and its companion files in the active game", name));
	return hdr;
}

void require_file(const std::string &name)
{
	if (!filesystem()->FileExists(name.c_str(), "GAME"))
		throw mcp::ToolError(std::format("model '{}' was not found in the mounted GAME filesystem (use model_search)", name));
}

void require_skin(studiohdr_t *hdr, int skin)
{
	const int count = std::max(1, hdr->numskinfamilies);
	if (skin < 0 || skin >= count)
		throw mcp::ToolError(std::format("skin {} is outside this model's range 0..{} (use model_info)", skin, count - 1));
}


bool usable_bounds(const Vector &mins, const Vector &maxs)
{
	for (int axis = 0; axis < 3; ++axis)
	{
		if (!std::isfinite(mins[axis]) || !std::isfinite(maxs[axis]) || mins[axis] > maxs[axis])
			return false;
	}
	return mins.x < maxs.x || mins.y < maxs.y || mins.z < maxs.z;
}

void studio_bounds(studiohdr_t *hdr, Vector &mins, Vector &maxs)
{
	// $bbox/view bounds are optional. Hammer's StudioModel::ExtractBbox uses the
	// current sequence's bbmin/bbmax (sequence zero for this non-animated preview),
	// while ExtractMovementBbox exposes the compiled hull. Never invent a unit box.
	mins = hdr->view_bbmin;
	maxs = hdr->view_bbmax;
	if (usable_bounds(mins, maxs))
		return;
	if (hdr->numlocalseq > 0)
	{
		const mstudioseqdesc_t *sequence = hdr->pLocalSeqdesc(0);
		mins = sequence->bbmin;
		maxs = sequence->bbmax;
		if (usable_bounds(mins, maxs))
			return;
	}
	mins = hdr->hull_min;
	maxs = hdr->hull_max;
	if (!usable_bounds(mins, maxs))
		throw mcp::ToolError("model has no usable studio view, sequence or hull bounds");
}

const std::vector<std::string> &model_index()
{
	static const std::vector<std::string> index = [] {
		IFileSystem *fs = filesystem();
		std::vector<std::string> models;
		std::vector<std::string> pending{"models"};
		std::set<std::string> directories{"models"};
		for (size_t i = 0; i < pending.size(); ++i)
		{
			const std::string folder = pending[i];
			FileFindHandle_t handle = FILESYSTEM_INVALID_FIND_HANDLE;
			const char *entry = fs->FindFirstEx((folder + "/*").c_str(), "GAME", &handle);
			struct FindScope
			{
				IFileSystem *fs;
				FileFindHandle_t handle;
				~FindScope() { if (handle != FILESYSTEM_INVALID_FIND_HANDLE) fs->FindClose(handle); }
			} find{fs, handle};
			for (; entry; entry = fs->FindNext(handle))
			{
				if (std::string_view(entry) == "." || std::string_view(entry) == "..")
					continue;
				std::string name = lower(folder + '/' + entry);
				if (fs->FindIsDirectory(handle))
				{
					if (directories.insert(name).second)
						pending.push_back(std::move(name));
				}
				else if (name.ends_with(".mdl"))
					models.push_back(std::move(name));
			}
		}
		std::sort(models.begin(), models.end());
		models.erase(std::unique(models.begin(), models.end()), models.end());
		return models;
	}();
	return index;
}

ITexture *render_target(IMaterialSystem *materials, int size)
{
	// Keep just the most recently used target. The material system owns its process-lifetime
	// teardown; do not call an unloaded engine interface from a DLL static destructor.
	static ITexture *target = nullptr;
	static int target_size = 0;
	if (target && target_size == size)
		return target;
	if (target)
	{
		target->DecrementReferenceCount();
		target->DeleteIfUnreferenced();
		target = nullptr;
	}
	materials->BeginRenderTargetAllocation();
	struct AllocationScope
	{
		IMaterialSystem *materials;
		~AllocationScope() { materials->EndRenderTargetAllocation(); }
	} allocation{materials};
	// Ex2, unlike Ex, returns a texture with refcount zero; keep one reference while cached.
	target = materials->CreateNamedRenderTargetTextureEx2(nullptr, size, size, RT_SIZE_NO_CHANGE,
	    IMAGE_FORMAT_RGBA8888, MATERIAL_RT_DEPTH_SEPARATE, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, 0);
	if (!target)
		throw mcp::ToolError("Hammer could not allocate an offscreen model preview render target");
	target->IncrementReferenceCount();
	if (target->IsError() || target->GetActualWidth() != size || target->GetActualHeight() != size)
	{
		target->DecrementReferenceCount();
		target->DeleteIfUnreferenced();
		target = nullptr;
		throw mcp::ToolError("Hammer could not allocate the requested preview size; request a smaller size");
	}
	target_size = size;
	return target;
}

struct MaterialFrame
{
	IMaterialSystem *materials;
	explicit MaterialFrame(IMaterialSystem *m) : materials(m) { materials->BeginFrame(0.0f); }
	~MaterialFrame() { materials->EndFrame(); }
};

struct TargetScope
{
	IMatRenderContext *context;
	TargetScope(IMatRenderContext *c, ITexture *target, int size) : context(c)
	{
		context->PushRenderTargetAndViewport(target, 0, 0, size, size);
		for (auto mode : {MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL})
		{
			context->MatrixMode(mode);
			context->PushMatrix();
		}
	}
	~TargetScope()
	{
		for (auto mode : {MATERIAL_MODEL, MATERIAL_VIEW, MATERIAL_PROJECTION})
		{
			context->MatrixMode(mode);
			context->PopMatrix();
		}
		context->MatrixMode(MATERIAL_MODEL);
		context->PopRenderTargetAndViewport();
	}
};

struct StudioFrame
{
	IStudioRender *studio;
	StudioRenderConfig_t previous{};
	explicit StudioFrame(IStudioRender *s) : studio(s)
	{
		studio->GetCurrentConfig(previous);
		studio->BeginFrame();
	}
	~StudioFrame()
	{
		studio->EndFrame();
		studio->UpdateConfig(previous);
	}
};
} // namespace

std::string path(const std::string &name)
{
	std::string result = relative_path(name);
	if (!result.starts_with("models/"))
		result = "models/" + result;
	if (!result.ends_with(".mdl"))
		result += ".mdl";
	if (result == "models/.mdl")
		throw mcp::ToolError("model must name a .mdl file (use model_search)");
	return result;
}

SearchResult search(const std::string &query, const std::string &folder, size_t offset, size_t limit)
{
	std::string root = folder.empty() ? "models" : relative_path(folder);
	if (root != "models" && !root.starts_with("models/"))
		root = "models/" + root;
	root += '/';
	const std::string needle = lower(query);
	SearchResult result;
	for (const std::string &name : model_index())
	{
		if (name.starts_with(root) && name.find(needle) != std::string::npos)
		{
			if (result.total++ >= offset && result.models.size() < limit)
				result.models.push_back(name);
		}
	}
	return result;
}

Info info(const std::string &name, bool details)
{
	Info result;
	result.model = path(name);
	require_file(result.model);
	IMDLCache *cache = model_cache();
	CacheLock lock(cache);
	ModelHandle mdl(cache, result.model);
	studiohdr_t *hdr = studio_header(mdl, result.model);
	result.name = hdr->pszName();
	result.version = hdr->version;
	result.checksum = hdr->checksum;
	result.flags = hdr->flags;
	result.studio_static_prop = (hdr->flags & STUDIOHDR_FLAGS_STATIC_PROP) != 0;
	result.static_prop_capable = result.studio_static_prop;
	// VBSP also rejects $staticprop models with physics prop_data unless allowstatic
	// is explicitly enabled. Tires, barrels and benches commonly hit this second rule.
	if (result.static_prop_capable && hdr->KeyValueText())
	{
		std::unique_ptr<KeyValues, void (*)(KeyValues *)> kv(new KeyValues(hdr->pszName()), [](KeyValues *value) { value->deleteThis(); });
		if (kv->LoadFromBuffer(hdr->pszName(), hdr->KeyValueText()))
			if (KeyValues *prop = kv->FindKey("prop_data"); prop && !prop->GetInt("allowstatic", 0))
				result.static_prop_capable = false;
	}
	result.has_physics = filesystem()->FileExists((result.model.substr(0, result.model.size() - 4) + ".phy").c_str(), "GAME");
	if (result.static_prop_capable)
		result.recommended_classname = "prop_static";
	else
	{
		if (result.has_physics)
			for (const char *candidate : {"prop_physics_multiplayer", "prop_physics"})
				if (auto *c = fgd::find(candidate); c && fgd::type(c) == fgd::ClassType::Point)
				{
					result.recommended_classname = candidate;
					break;
				}
		if (result.recommended_classname.empty())
			result.recommended_classname = "prop_dynamic";
	}
	Vector mins, maxs;
	studio_bounds(hdr, mins, maxs);
	result.mins = vec3(mins);
	result.maxs = vec3(maxs);
	result.hull_mins = vec3(hdr->hull_min);
	result.hull_maxs = vec3(hdr->hull_max);
	result.bones = hdr->numbones;
	result.skins = std::max(1, hdr->numskinfamilies);
	if (!details)
		return result;
	result.materials.reserve(hdr->numtextures);
	result.material_paths.reserve(hdr->numcdtextures);
	result.skin_materials.reserve(hdr->numskinfamilies);
	result.bodygroups.reserve(hdr->numbodyparts);
	result.sequences.reserve(hdr->numlocalseq);
	for (int i = 0; i < hdr->numtextures; ++i)
		result.materials.emplace_back(hdr->pTexture(i)->pszName());
	for (int i = 0; i < hdr->numcdtextures; ++i)
		result.material_paths.emplace_back(hdr->pCdtexture(i));
	for (int skin = 0; skin < hdr->numskinfamilies; ++skin)
	{
		std::vector<int> refs;
		refs.reserve(hdr->numskinref);
		const short *indices = hdr->pSkinref(skin * hdr->numskinref);
		for (int i = 0; i < hdr->numskinref; ++i)
			refs.push_back(indices[i]);
		result.skin_materials.push_back(std::move(refs));
	}
	for (int i = 0; i < hdr->numbodyparts; ++i)
	{
		const mstudiobodyparts_t *part = hdr->pBodypart(i);
		Bodygroup group;
		group.name = part->pszName();
		group.base = part->base;
		for (int j = 0; j < part->nummodels; ++j)
			group.models.emplace_back(part->pModel(j)->pszName());
		result.bodygroups.push_back(std::move(group));
	}
	for (int i = 0; i < hdr->numlocalseq; ++i)
	{
		const mstudioseqdesc_t *sequence = hdr->pLocalSeqdesc(i);
		result.sequences.push_back({sequence->pszLabel(), sequence->pszActivityName(), sequence->flags,
		    vec3(sequence->bbmin), vec3(sequence->bbmax)});
	}
	return result;
}

Vec3 placement_origin(MapDoc *d, Vec3 origin, Vec3 angles, Vec3 mins, Vec3 maxs,
    bool align_bottom, bool drop_to_floor)
{
	if (!align_bottom && !drop_to_floor)
		return origin;
	matrix3x4_t rotation;
	AngleMatrix(QAngle(angles.x, angles.y, angles.z), rotation);
	float bottom = std::numeric_limits<float>::infinity();
	for (int i = 0; i < 8; ++i)
	{
		Vector corner(i & 1 ? maxs.x : mins.x, i & 2 ? maxs.y : mins.y, i & 4 ? maxs.z : mins.z), rotated;
		VectorRotate(corner, rotation, rotated);
		bottom = std::min(bottom, rotated.z);
	}
	if (drop_to_floor)
	{
		float floor = -std::numeric_limits<float>::infinity();
		obj::for_each_descendant(doc::world(d), [&](MapClass *o) {
			MapSolid *s = solid::cast(o);
			if (!s)
				return true;
			for (MapClass *p = obj::parent(o); p; p = obj::parent(p))
				if (entity::cast(p))
					return true; // world brushes only, including those nested in groups
			for (int i = 0; i < solid::face_count(s); ++i)
			{
				Vec3 normal;
				float distance;
				face::plane(solid::face(s, i), normal, distance);
				if (normal.z <= 0.00001f)
					continue;
				const float z = (distance - normal.x * origin.x - normal.y * origin.y) / normal.z;
				if (z > origin.z + 0.001f || z <= floor)
					continue;
				bool inside = true;
				for (int j = 0; j < solid::face_count(s); ++j)
				{
					Vec3 n;
					float dist;
					face::plane(solid::face(s, j), n, dist);
					if (n.x * origin.x + n.y * origin.y + n.z * z > dist + 0.01f)
					{
						inside = false;
						break;
					}
				}
				if (inside)
					floor = z;
			}
			return true;
		});
		if (!std::isfinite(floor))
			throw mcp::ToolError("drop_to_floor found no world-brush surface below origin; move origin above a world brush or omit drop_to_floor");
		origin.z = floor;
	}
	const double z = static_cast<double>(origin.z) - bottom;
	const double integral = std::round(z);
	origin.z = static_cast<float>(std::abs(z - integral) < 0.01 ? integral : std::round(z * 1000.0) / 1000.0);
	if (origin.z == 0.0f)
		origin.z = 0.0f; // Keep the stored/serialized origin free of negative zero.
	return origin;
}

std::vector<uint8_t> preview(const std::string &name, int skin, Vec3 angles, int size)
{
	if (size < 32 || size > 2048)
		throw mcp::ToolError("size must be an integer between 32 and 2048 pixels");
	if (!std::isfinite(angles.x) || !std::isfinite(angles.y) || !std::isfinite(angles.z))
		throw mcp::ToolError("angles must contain finite pitch, yaw and roll values");
	const std::string filename = path(name);
	require_file(filename);
	auto *materials = MaterialSystemInterface();
	auto *studio = g_pStudioRender;
	if (!materials || !studio)
		throw mcp::ToolError("Hammer's material system and VStudioRender025 interface are required for model previews");
	// Allocation can release/restore material-system resources. Complete it before obtaining
	// studio hardware pointers and keep the MDL cache locked throughout the subsequent draw.
	ITexture *target = render_target(materials, size);
	IMDLCache *cache = model_cache();
	CacheLock lock(cache);
	ModelHandle mdl(cache, filename);
	studiohdr_t *hdr = studio_header(mdl, filename);
	require_skin(hdr, skin);
	studiohwdata_t *hardware = cache->GetHardwareData(mdl.handle);
	if (!hardware || hdr->numbodyparts == 0)
		throw mcp::ToolError(std::format("model '{}' has no renderable hardware mesh; check its .vvd/.vtx companion files", filename));
	if (hdr->numbones < 0 || hdr->numbones > MAXSTUDIOBONES)
		throw mcp::ToolError("model exceeds the studio renderer's supported bone count");

	matrix3x4_t model_to_world;
	AngleMatrix(QAngle(angles.x, angles.y, angles.z), model_to_world);
	matrix3x4_t bones[MAXSTUDIOBONES];
	MatrixCopy(model_to_world, bones[0]);
	for (int i = 0; i < hdr->numbones; ++i)
	{
		const mstudiobone_t *bone = hdr->pBone(i);
		if (bone->parent < -1 || bone->parent >= i)
			throw mcp::ToolError("model has an invalid parent-first studio bone hierarchy");
		matrix3x4_t local;
		QuaternionMatrix(bone->quat, bone->pos, local);
		ConcatTransforms(bone->parent == -1 ? model_to_world : bones[bone->parent], local, bones[i]);
	}
	// Rotating the bounding-sphere centre with the model keeps every requested angle framed.
	Vector mins, maxs;
	studio_bounds(hdr, mins, maxs);
	Vector center;
	VectorTransform((mins + maxs) * 0.5f, model_to_world, center);
	const float radius = (maxs - mins).Length() * 0.5f;
	if (!std::isfinite(radius) || radius <= 0.0f)
		throw mcp::ToolError("model has empty or invalid studio render bounds");
	constexpr float fov = 40.0f;
	const float distance = radius * 1.12f / std::sin(fov * 0.5f * 3.14159265358979323846f / 180.0f);
	Vector forward(-1.0f, 1.0f, -0.7f);
	VectorNormalize(forward);
	Vector right;
	CrossProduct(forward, Vector(0, 0, 1), right);
	VectorNormalize(right);
	Vector up;
	CrossProduct(right, forward, up);
	const Vector camera = center - forward * distance;
	VMatrix view(right.x, right.y, right.z, -DotProduct(right, camera),
	    up.x, up.y, up.z, -DotProduct(up, camera),
	    -forward.x, -forward.y, -forward.z, DotProduct(forward, camera),
	    0, 0, 0, 1);

	std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4);
	view::draw_settled([&](bool last) {
		MaterialFrame material_frame(materials);
		CMatRenderContextPtr context(materials);
		if (!context)
			throw mcp::ToolError("Hammer could not acquire a material render context");
		TargetScope target_scope(context, target, size);
		context->ClearColor4ub(28, 31, 36, 255);
		context->ClearBuffers(true, true, true);
		context->MatrixMode(MATERIAL_PROJECTION);
		context->LoadIdentity();
		context->PerspectiveX(fov, 1.0, std::max(0.01f, distance - radius * 1.5f), distance + radius * 2.0f);
		context->MatrixMode(MATERIAL_VIEW);
		context->LoadMatrix(view);
		context->MatrixMode(MATERIAL_MODEL);
		context->LoadIdentity();
		context->SetLightingOrigin(center);

		StudioFrame studio_frame(studio);
		StudioRenderConfig_t config{};
		config.drawEntities = 1;
		config.skin = skin;
		config.bEyeMove = true;
		config.bEyes = true;
		config.bFlex = true;
		config.bSoftwareLighting = true;
		studio->UpdateConfig(config);
		studio->SetViewState(camera, right, up, forward);
		Vector ambient[6];
		for (Vector &color : ambient)
			color.Init(1, 1, 1);
		studio->SetAmbientLightColors(ambient);
		studio->SetLocalLights(0, nullptr);
		const float white[3]{1, 1, 1};
		studio->SetColorModulation(white);
		studio->SetAlphaModulation(1);
		studio->ForcedMaterialOverride(nullptr);
		DrawModelInfo_t draw{};
		draw.m_pStudioHdr = hdr;
		draw.m_pHardwareData = hardware;
		draw.m_Decals = STUDIORENDER_DECAL_INVALID;
		draw.m_Skin = skin;
		draw.m_Body = 0;
		draw.m_HitboxSet = 0;
		draw.m_Lod = 0;
		draw.m_LightingState.m_vecLightingOrigin = center;
		for (Vector &color : draw.m_LightingState.m_vecAmbientCube)
			color.Init(1, 1, 1);
		float flex_weights[MAXSTUDIOFLEXDESC]{};
		studio->DrawModel(nullptr, draw, bones, flex_weights, flex_weights, Vector(0, 0, 0));
		if (last)
			context->ReadPixels(0, 0, size, size, pixels.data(), IMAGE_FORMAT_RGBA8888);
	});
	// Material shaders may repurpose destination alpha; the preview is an opaque composition.
	for (size_t i = 3; i < pixels.size(); i += 4)
		pixels[i] = 255;
	return util::encode_png(pixels.data(), size, size, 4, size * 4);
}
} // namespace hm::model
