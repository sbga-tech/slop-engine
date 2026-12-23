#pragma once
#include <string>
#include <vector>

#include "mcp/core.h"

namespace hm::check
{
// Keep these IDs stable for map_check clients.
enum class Type
{
	NoPlayerStart, MixedFace, DuplicatePlanes, MissingTarget, InvalidTexture, SolidStructure,
	UnusedKeyvalues, EmptyEntity, DuplicateKeys, SolidContents, InvalidTextureAxes,
	DuplicateFaceIDs, DuplicateNodeIDs, BadConnections, HiddenGroupHiddenChildren,
	HiddenGroupVisibleChildren, HiddenGroupMixedChildren, HiddenObjectNoVisGroup,
	HiddenChildOfEntity, IllegallyHiddenObject, KillInputRaceCondition, OverlayFaceList, MultipleSuns
};

// Durable references only: no Hammer pointers survive a check/tool call. A face is addressed
// by both its owning solid and its index because a duplicate face ID is not a unique reference.
struct Problem
{
	Type type;
	std::vector<int> ids;
	std::string description;
	std::string key;
	std::string value;
	int face = -1;
	int face_id = 0;
	int point = -1;
	bool operator==(const Problem &) const = default;
};
const char *type_name(Type type);
bool fixable(Type type);

// UI-thread-only. Mirrors Hammer's Check for Problems without opening the dialog.
std::vector<Problem> run(MapDoc *doc, bool visible_only = false);
// All source-defined brush checks, including the duplicate-plane checker disabled in DoCheck.
std::vector<Problem> check_solids(MapDoc *doc, const std::vector<MapSolid *> &solids);
struct FixResult
{
	int fixed = 0;
	std::vector<int> ids;
};
// One undo step. Re-resolves every object/face and skips problems made obsolete by an earlier fix.
FixResult fix(MapDoc *doc, const std::vector<Problem> &problems, bool visible_only);
} // namespace hm::check
