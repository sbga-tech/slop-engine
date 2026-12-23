#pragma once
// Game-filesystem model browsing, studio metadata, and offscreen studio rendering.
// All entry points run on Hammer's UI thread. No Hammer addresses are redeclared here:
// Uses Hammer's mounted filesystem, model cache and StudioRender instance.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "mcp/core.h"

namespace hm::model
{
struct SearchResult
{
	std::vector<std::string> models;
	size_t total = 0;
};

struct Bodygroup
{
	std::string name;
	int base = 0;
	std::vector<std::string> models;
};

struct Sequence
{
	std::string name;
	std::string activity;
	int flags = 0;
	Vec3 mins, maxs;
};

struct Info
{
	std::string model;
	std::string name;
	int version = 0;
	int checksum = 0;
	int flags = 0;
	bool static_prop_capable = false;
	bool studio_static_prop = false; // raw $staticprop flag; prop_data may still forbid static use
	bool has_physics = false;
	std::string recommended_classname;
	Vec3 mins, maxs;
	Vec3 hull_mins, hull_maxs;
	int bones = 0;
	int skins = 0;
	std::vector<std::string> materials;
	std::vector<std::string> material_paths;
	std::vector<std::vector<int>> skin_materials;
	std::vector<Bodygroup> bodygroups;
	std::vector<Sequence> sequences; // locally compiled sequences, not imported animation groups
};

// Canonical game-relative path, including models/ and .mdl. Rejects absolute paths and traversal.
std::string path(const std::string &name);
// Case-insensitive substring search in the mounted GAME filesystem, recursively under folder.
// The filesystem index is built once; model data itself remains owned by Hammer's model cache.
SearchResult search(const std::string &query, const std::string &folder, size_t offset, size_t limit);
// details=false reads only placement/capability fields, without material/animation arrays.
Info info(const std::string &name, bool details = true);
// Rotate the supplied local bounds (FGD size, player feet offset, then model bounds), then optionally
// place their bottom at origin.z or on the first world-brush surface below origin.
// Computed Z is snapped to .001; values within .01 of an integer become integral.
// Throws before creating an entity when no floor is hit.
Vec3 placement_origin(MapDoc *d, Vec3 origin, Vec3 angles, Vec3 mins, Vec3 maxs,
    bool align_bottom, bool drop_to_floor);
// Square PNG, opaque dark background, bind pose, bodygroup 0. Angles are Source pitch/yaw/roll.
// Uses the real model materials and an ambient-lit studio draw into a separate depth-backed target.
std::vector<uint8_t> preview(const std::string &name, int skin, Vec3 angles, int size);
} // namespace hm::model
