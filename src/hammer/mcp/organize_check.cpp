#include "mcp/prelude.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "IEditorTexture.h"
#include "MapOverlay.h"
#include "Options.h"

#include "mcp/brushes.h"
#include "mcp/entities.h"
#include "mcp/organize_check.h"
#include "mcp/tools.h"

namespace
{
using namespace hm;
using hm::check::Problem;
using hm::check::Type;

GameClassDef *definition(MapEntity *e) { return e->GetClass(); }
int face_id(MapFace *f) { return f->GetFaceID(); }

Problem &add(std::vector<Problem> &out, Type type, MapClass *o, std::string description)
{
	Problem p{type};
	if (o)
		p.ids.push_back(obj::id(o));
	p.description = std::move(description);
	out.push_back(std::move(p));
	return out.back();
}
void set_face(Problem &p, MapSolid *s, int index)
{
	p.face = index;
	p.face_id = face_id(solid::face(s, index));
}

void mixed_faces(MapSolid *s, std::vector<Problem> &out)
{
	const int n = solid::face_count(s);
	if (n == 0)
		return;
	const bool first_liquid = solid::face(s, 0)->texture.texture[0] == '*';
	for (int i = 1; i < n; ++i)
	{
		if ((solid::face(s, i)->texture.texture[0] == '*') != first_liquid)
		{
			add(out, Type::MixedFace, s, "Solid mixes liquid ('*') and non-liquid face textures.");
			return;
		}
	}
}
void duplicate_planes(MapSolid *s, std::vector<Problem> &out)
{
	const int n = solid::face_count(s);
	for (int i = 0; i < n; ++i)
	{
		Vec3 a;
		float distance;
		face::plane(solid::face(s, i), a, distance);
		for (int j = 0; j < i; ++j)
		{
			Vec3 b;
			face::plane(solid::face(s, j), b, distance);
			if (a.x == b.x && a.y == b.y && a.z == b.z)
			{
				auto &p = add(out, Type::DuplicatePlanes, s, "Solid has faces with identical plane normals.");
				set_face(p, s, i);
				return;
			}
		}
	}
}
void duplicate_face_ids(const std::vector<MapSolid *> &solids, std::vector<Problem> &out)
{
	std::unordered_map<int, int> counts;
	for (MapSolid *s : solids)
		for (int i = 0, n = solid::face_count(s); i < n; ++i)
			++counts[face_id(solid::face(s, i))];
	for (MapSolid *s : solids)
	{
		for (int i = 0, n = solid::face_count(s); i < n; ++i)
		{
			const int id = face_id(solid::face(s, i));
			if (counts[id] > 1)
			{
				// The native detector has an inverted Find check and never seeds its duplicate
				// list. Report all affected faces, using durable solid/index/ID references.
				auto &p = add(out, Type::DuplicateFaceIDs, s, std::format("Face ID {} is already used by another face.", id));
				set_face(p, s, i);
			}
		}
	}
}
void integrity(MapSolid *s, std::vector<Problem> &out)
{
	for (int i = 0, n = solid::face_count(s); i < n; ++i)
	{
		CCheckFaceInfo info;
		info.szDescription[0] = '\0';
		if (!solid::face(s, i)->CheckFace(&info))
		{
			auto &p = add(out, Type::SolidStructure, s, std::format("Invalid solid face {}: {}", i, info.szDescription));
			set_face(p, s, i);
			p.point = info.iPoint;
			return;
		}
	}
}
void contents(MapSolid *s, std::vector<Problem> &out)
{
	const int n = solid::face_count(s);
	if (n == 0)
		return; // The native checker dereferences face zero; there is no content to compare.
	const auto first = solid::face(s, 0)->texture.q2contents;
	for (int i = 1; i < n; ++i)
	{
		if (solid::face(s, i)->texture.q2contents != first)
		{
			add(out, Type::SolidContents, s, "Quake II solid has inconsistent face contents flags.");
			return;
		}
	}
}
void textures(MapSolid *s, std::vector<Problem> &out)
{
	for (int i = 0, n = solid::face_count(s); i < n; ++i)
	{
		MapFace *f = solid::face(s, i);
		auto *texture = f->GetTexture();
		if (!texture || texture->IsDummy())
		{
			auto &p = add(out, Type::InvalidTexture, s, std::format("Invalid texture ({}).", f->texture.texture));
			set_face(p, s, i);
			p.value = f->texture.texture;
			return;
		}
		if (!f->IsTextureAxisValid())
		{
			auto &p = add(out, Type::InvalidTextureAxes, s, std::format("Face {} has invalid texture axes.", i));
			set_face(p, s, i);
			return;
		}
	}
}

bool target_exists(MapDoc *d, const std::string &target, bool class_names, bool visible_only)
{
	for (const char *special : {"!activator", "!caller", "!player", "!self"})
		if (_stricmp(target.c_str(), special) == 0)
			return true;
	CMapEntityList found;
	if (d->FindEntitiesByName(found, target.c_str(), visible_only))
		return true;
	return class_names && d->FindEntitiesByClassName(found, target.c_str(), visible_only);
}
void check_target(MapDoc *d, MapEntity *e, const std::string &key, bool class_names, bool visible_only, std::vector<Problem> &out)
{
	const auto target = entity::get(e, key);
	if (target && !target_exists(d, *target, class_names, visible_only))
	{
		auto &p = add(out, Type::MissingTarget, e, std::format("Entity keyvalue \"{}\" refers to missing target \"{}\".", key, *target));
		p.key = key;
		p.value = *target;
	}
}
void missing_targets(MapDoc *d, MapEntity *e, bool visible_only, std::vector<Problem> &out)
{
	auto *cls = definition(e);
	if (!cls)
	{
		check_target(d, e, "target", false, visible_only, out);
		return;
	}
	for (int i = 0, n = fgd::var_count(cls); i < n; ++i)
	{
		auto *var = fgd::var_at(cls, i);
		if (!var)
			continue;
		const auto type = var->GetType();
		if (type == ivTargetDest || type == ivTargetNameOrClass)
			check_target(d, e, fgd::var_name(var), type == ivTargetNameOrClass, visible_only, out);
	}
}
void unused_keys(MapEntity *e, std::vector<Problem> &out)
{
	auto *cls = definition(e);
	if (!cls || _stricmp(entity::classname(e).c_str(), "multi_manager") == 0)
		return;
	for (const auto &[key, value] : entity::keyvalues(e))
	{
		if (!fgd::var_find(cls, key))
		{
			auto &p = add(out, Type::UnusedKeyvalues, e, std::format("Entity ({}) has unused keyvalue \"{}\".", entity::classname(e), key));
			p.key = key;
			p.value = value;
			return; // Native check reports one key; its fix removes all unused keys.
		}
	}
}
void duplicate_node_ids(const std::vector<MapEntity *> &entities, std::vector<Problem> &out)
{
	std::unordered_map<int, int> counts;
	std::vector<std::pair<MapEntity *, int>> nodes;
	for (auto *e : entities)
	{
		auto *cls = definition(e);
		if (!cls)
			continue;
		if (!cls->IsNodeClass())
			continue;
		const auto value = entity::get(e, "nodeid");
		const int id = value ? std::atoi(value->c_str()) : 0;
		if (id != 0)
		{
			++counts[id];
			nodes.emplace_back(e, id);
		}
	}
	for (auto [e, id] : nodes)
		if (counts[id] > 1)
			add(out, Type::DuplicateNodeIDs, e, std::format("Node ID {} is used by more than one node entity.", id)).value = std::to_string(id);
}
void visgroups(MapDoc *d, MapClass *o, std::vector<Problem> &out)
{
	// EnumChildrenRecurseGroupsOnly: inspect every direct child, recurse only through groups.
	// This pass intentionally ignores visible_only, just like the native DoCheck callback.
	for (auto *child : obj::children(o))
	{
		const bool group = obj::kind(child) == ObjKind::Group;
		if (!child->IsVisGroupShown())
		{
			if (group)
			{
				bool hidden = false, visible = false;
				for (auto *member : obj::children(child))
				{
					visible |= member->IsVisGroupShown();
					hidden |= !member->IsVisGroupShown();
				}
				const Type type = hidden && !visible ? Type::HiddenGroupHiddenChildren :
				                  !hidden && visible ? Type::HiddenGroupVisibleChildren : Type::HiddenGroupMixedChildren;
				add(out, type, child, "Group is illegally hidden by visgroups; its child visibility must be preserved when repairing it.");
			}
			else if (!d->VisGroups_ObjectCanBelongToVisGroup(child))
				add(out, Type::IllegallyHiddenObject, child, "Object is hidden by visgroups but cannot belong to a visgroup.");
			else if (child->GetVisGroupCount() == 0)
				add(out, Type::HiddenObjectNoVisGroup, child, "Object is hidden by visgroups but belongs to no visgroup.");
		}
		if (group)
			visgroups(d, child, out);
	}
}

bool overlay_missing_faces(MapEntity *e)
{
	const auto &children = *e->GetChildren();
	FOR_EACH_OBJ(children, i)
	{
		auto *overlay = dynamic_cast<CMapOverlay *>(children.Element(i)());
		if (overlay && overlay->GetFaceCount() == 0)
			return true;
	}
	return false;
}

int first_sun(MapWorld *world)
{
	const int count = world->EntityList_GetCount();
	int i = 0;
	for (; i < count; ++i)
		if (world->EntityList_GetEntity(i)->IsClass("light_environment"))
			break;
	return i;
}

bool quake2(MapDoc *d) { return d->GetGame() && d->GetGame()->GetMapFormat() == mfQuake2; }

bool same_reference(const Problem &a, const Problem &b)
{
	return a.type == b.type && a.ids == b.ids && a.face == b.face && a.face_id == b.face_id && a.key == b.key && a.value == b.value;
}

bool still_present(MapDoc *d, const Problem &p, bool visible_only)
{
	auto *o = obj::find_by_id(d, p.ids.front());
	if (!o)
		return false;
	const bool visibility_error = p.type >= Type::HiddenGroupHiddenChildren && p.type <= Type::IllegallyHiddenObject;
	if (visible_only && !visibility_error && !obj::visible(o))
		return false;
	std::vector<Problem> current;
	switch (p.type)
	{
	case Type::DuplicatePlanes:
	case Type::SolidStructure:
	case Type::SolidContents:
	case Type::InvalidTexture:
	case Type::InvalidTextureAxes:
		if (auto *s = solid::cast(o))
		{
			if (p.type == Type::DuplicatePlanes) duplicate_planes(s, current);
			else if (p.type == Type::SolidStructure) integrity(s, current);
			else if (p.type == Type::SolidContents) contents(s, current);
			else textures(s, current);
		}
		break;
	case Type::DuplicateFaceIDs:
	{
		auto *s = solid::cast(o);
		if (!s || p.face < 0 || p.face >= solid::face_count(s) || face_id(solid::face(s, p.face)) != p.face_id)
			return false;
		int count = 0;
		obj::for_each_descendant(doc::world(d), [&](MapClass *child) {
			if (!visible_only || obj::visible(child))
				if (auto *other = solid::cast(child))
					for (int i = 0, n = solid::face_count(other); i < n; ++i)
						if (face_id(solid::face(other, i)) == p.face_id && ++count > 1) return false;
			return true;
		});
		return count > 1;
	}
	case Type::MissingTarget:
		if (auto *e = entity::cast(o)) missing_targets(d, e, visible_only, current);
		break;
	case Type::UnusedKeyvalues:
		if (auto *e = entity::cast(o)) unused_keys(e, current);
		break;
	case Type::EmptyEntity:
		if (auto *e = entity::cast(o)) return !e->IsPlaceholder() && e->GetChildCount() == 0;
		return false;
	case Type::BadConnections:
		if (auto *e = entity::cast(o)) return CEntityConnection::ValidateOutputConnections(e, visible_only) == CONNECTION_BAD;
		return false;
	case Type::DuplicateNodeIDs:
	{
		std::vector<MapEntity *> entities;
		obj::for_each_descendant(doc::world(d), [&](MapClass *child) {
			if (!visible_only || obj::visible(child))
				if (auto *e = entity::cast(child)) entities.push_back(e);
			return true;
		});
		duplicate_node_ids(entities, current);
		break;
	}
	case Type::HiddenGroupHiddenChildren:
	case Type::HiddenGroupVisibleChildren:
	case Type::HiddenGroupMixedChildren:
	case Type::HiddenObjectNoVisGroup:
	case Type::HiddenChildOfEntity:
	case Type::IllegallyHiddenObject:
		visgroups(d, doc::world(d), current);
		break;
	case Type::OverlayFaceList:
		if (auto *e = entity::cast(o)) return overlay_missing_faces(e);
		return false;
	case Type::MultipleSuns:
	{
		auto *e = entity::cast(o);
		if (!e || !e->IsClass("light_environment"))
			return false;
		auto *world = doc::world(d);
		return world->EntityList_GetEntity(first_sun(world)) != e;
	}
	default:
		return false; // Unfixable or source-only, never-generated error types.
	}
	return std::any_of(current.begin(), current.end(), [&](const Problem &q) { return same_reference(p, q); });
}

void repair_solid(MapSolid *s, Type type)
{
	switch (type)
	{
	case Type::DuplicatePlanes:
		for (int i = 0; i < s->GetFaceCount(); ++i)
			for (int j = s->GetFaceCount() - 1; j > i; --j)
				if (s->GetFace(i)->plane.normal == s->GetFace(j)->plane.normal)
					s->DeleteFace(j);
		break;
	case Type::SolidStructure:
		for (int i = s->GetFaceCount() - 1; i >= 0; --i)
		{
			auto *f = s->GetFace(i);
			if (!f->CheckFace()) f->Fix();
			if (f->GetPointCount() == 0) s->DeleteFace(i);
		}
		s->CreateFromPlanes();
		break;
	case Type::SolidContents:
		for (int i = 1, n = s->GetFaceCount(); i < n; ++i)
			s->GetFace(i)->texture.q2contents = s->GetFace(0)->texture.q2contents;
		break;
	case Type::InvalidTexture:
		for (int i = 0, n = s->GetFaceCount(); i < n; ++i)
		{
			auto *f = s->GetFace(i);
			auto *tex = f->GetTexture();
			if (!tex || tex->IsDummy()) f->SetTexture(GetDefaultTextureName());
		}
		break;
	case Type::InvalidTextureAxes:
		for (int i = 0, n = s->GetFaceCount(); i < n; ++i)
		{
			auto *f = s->GetFace(i);
			if (!f->IsTextureAxisValid())
				f->InitializeTextureAxes(Options.GetTextureAlignment(), INIT_TEXTURE_FORCE | INIT_TEXTURE_AXES);
		}
		break;
	default:
		break;
	}
}

void repair_visgroup(MapDoc *d, MapClass *o, Type type)
{
	// Repair the object without recursively changing its children's own visibility.
	o->ResetOwnVisGroupState();
	if (type == Type::IllegallyHiddenObject)
		return;
	const bool hidden = type == Type::HiddenGroupHiddenChildren || type == Type::HiddenObjectNoVisGroup;
	CMapObjectList objects;
	objects.AddToTail(o);
	d->VisGroups_CreateNamedVisGroup(objects, hidden ? "_hidden by Check for Problems" : "found by Check for Problems", hidden, false);
}

bool repair(MapDoc *d, MapClass *o, const Problem &p, bool visible_only)
{
	switch (p.type)
	{
	case Type::DuplicatePlanes:
	case Type::SolidStructure:
	case Type::SolidContents:
	case Type::InvalidTexture:
	case Type::InvalidTextureAxes:
		repair_solid(static_cast<MapSolid *>(o), p.type);
		break;
	case Type::UnusedKeyvalues:
	{
		auto *e = static_cast<MapEntity *>(o);
		auto *cls = e->GetClass();
		for (int i = e->GetFirstKeyValue(), next; i != e->GetInvalidKeyValue(); i = next)
		{
			next = e->GetNextKeyValue(i);
			const char *key = e->GetKey(i);
			if (!cls->VarForName(key))
			{
				char name[KEYVALUE_MAX_KEY_LENGTH];
				V_strncpy(name, key, sizeof(name));
				e->DeleteKeyValue(name);
			}
		}
		break;
	}
	case Type::DuplicateNodeIDs:
		static_cast<MapEntity *>(o)->AssignNodeID();
		break;
	case Type::BadConnections:
		CEntityConnection::FixBadConnections(static_cast<MapEntity *>(o), visible_only);
		break;
	case Type::HiddenGroupHiddenChildren:
	case Type::HiddenGroupVisibleChildren:
	case Type::HiddenGroupMixedChildren:
	case Type::HiddenObjectNoVisGroup:
	case Type::HiddenChildOfEntity:
	case Type::IllegallyHiddenObject:
		repair_visgroup(d, o, p.type);
		break;
	case Type::EmptyEntity:
	case Type::OverlayFaceList:
	case Type::MultipleSuns:
		GetHistory()->KeepForDestruction(o);
		doc::remove_object(d, o);
		return false;
	default:
		break;
	}
	return true;
}
} // namespace

namespace hm::check
{
const char *type_name(Type type)
{
	static constexpr const char *names[] = {
		"no_player_start", "mixed_face", "duplicate_planes", "missing_target", "invalid_texture", "solid_structure",
		"unused_keyvalues", "empty_entity", "duplicate_keys", "solid_contents", "invalid_texture_axes",
		"duplicate_face_ids", "duplicate_node_ids", "bad_connections", "hidden_group_hidden_children",
		"hidden_group_visible_children", "hidden_group_mixed_children", "hidden_object_no_visgroup",
		"hidden_child_of_entity", "illegally_hidden_object", "kill_input_race_condition", "overlay_face_list", "multiple_suns"};
	return names[static_cast<int>(type)];
}
bool fixable(Type type) { return type != Type::NoPlayerStart && type != Type::MixedFace; }

std::vector<Problem> run(MapDoc *d, bool visible_only)
{
	std::vector<MapSolid *> solids;
	std::vector<MapEntity *> entities;
	auto *world = doc::world(d);
	obj::for_each_descendant(world, [&](MapClass *o) {
		if (!visible_only || obj::visible(o))
		{
			if (auto *s = solid::cast(o)) solids.push_back(s);
			if (auto *e = entity::cast(o)) entities.push_back(e);
		}
		return true;
	});
	std::vector<Problem> out;
	const bool player = std::any_of(entities.begin(), entities.end(), [](MapEntity *e) {
		return e->IsPlaceholder() && e->IsClass("info_player_start");
	});
	if (!player)
		add(out, Type::NoPlayerStart, nullptr, "There is no info_player_start point entity in the checked map.");
	for (auto *s : solids) mixed_faces(s, out);
	// Preserve the source checker as well as the active DoCheck passes. Valve disabled this
	// call in DoCheck, but it remains a useful and safely repairable structural problem.
	for (auto *s : solids) duplicate_planes(s, out);
	duplicate_face_ids(solids, out);
	duplicate_node_ids(entities, out);
	for (auto *s : solids) integrity(s, out);
	if (quake2(d))
		for (auto *s : solids) contents(s, out);
	for (auto *s : solids) textures(s, out);
	for (auto *e : entities) unused_keys(e, out);
	for (auto *e : entities)
		if (!e->IsPlaceholder() && e->GetChildCount() == 0)
			add(out, Type::EmptyEntity, e, std::format("Solid entity ({}) is empty.", entity::classname(e)));
	for (auto *e : entities) missing_targets(d, e, visible_only, out);
	for (auto *e : entities)
		if (CEntityConnection::ValidateOutputConnections(e, visible_only) == CONNECTION_BAD)
			add(out, Type::BadConnections, e, std::format("Entity ({}) has bad I/O connections.", entity::classname(e)));
	visgroups(d, world, out);
	for (auto *e : entities)
		if (overlay_missing_faces(e))
			add(out, Type::OverlayFaceList, e, "Overlay has no assigned brush faces.");
	// The compile tools use the first sun, even when the check is limited to visible objects.
	for (int i = first_sun(world) + 1, n = world->EntityList_GetCount(); i < n; ++i)
	{
		auto *e = world->EntityList_GetEntity(i);
		if (e->IsClass("light_environment") && (!visible_only || obj::visible(e)))
			add(out, Type::MultipleSuns, e, "Extra light_environment; the compile tools use only the first light_environment.");
	}
	// DuplicateKeys and HiddenChildOfEntity are not generated by the reference source;
	// KillInputRaceCondition is only an unimplemented source comment, not a runnable check.
	return out;
}

std::vector<Problem> check_solids(MapDoc *d, const std::vector<MapSolid *> &solids)
{
	std::vector<Problem> out;
	std::unordered_set<int> ids;
	for (auto *s : solids)
	{
		ids.insert(obj::id(s));
		mixed_faces(s, out);
		duplicate_planes(s, out);
	}
	// Duplicate IDs are map-wide, even when only one solid is requested. Walk the map
	// once for the whole request, not once per requested solid.
	std::vector<Problem> duplicates;
	duplicate_face_ids(brush::world_solids(d), duplicates);
	for (auto &p : duplicates)
		if (ids.contains(p.ids.front()))
			out.push_back(std::move(p));
	const bool check_contents = quake2(d);
	for (auto *s : solids)
	{
		integrity(s, out);
		if (check_contents) contents(s, out);
		textures(s, out);
	}
	return out;
}

FixResult fix(MapDoc *d, const std::vector<Problem> &problems, bool visible_only)
{
	FixResult result;
	if (std::none_of(problems.begin(), problems.end(), [](const Problem &p) { return fixable(p.type); }))
		return result;
	Undo undo(d, "Fix Problems");
	std::set<int> kept;
	std::unordered_set<int> used_face_ids;
	const bool has_duplicate_faces = std::any_of(problems.begin(), problems.end(), [](const Problem &p) { return p.type == Type::DuplicateFaceIDs; });
	if (has_duplicate_faces)
		for (auto *s : brush::world_solids(d))
			for (int i = 0, n = solid::face_count(s); i < n; ++i)
				used_face_ids.insert(face_id(solid::face(s, i)));
	for (const auto &p : problems)
	{
		if (!fixable(p.type) || p.ids.empty())
			continue;
		// Earlier fixes may remove an entity, alter face indices, remove all unused keys,
		// or resolve another duplicate node ID. Recheck references before every mutation.
		if (!still_present(d, p, visible_only))
			continue;
		auto *o = obj::require_by_id(d, p.ids.front());
		if (kept.insert(p.ids.front()).second)
			undo.keep(o);
		if (p.type >= Type::HiddenGroupHiddenChildren && p.type <= Type::IllegallyHiddenObject)
			obj::for_each_descendant(o, [&](MapClass *child) {
				if (kept.insert(obj::id(child)).second) undo.keep(child);
				return true;
			});
		if (p.type == Type::MissingTarget)
		{
			auto *e = entity::cast(o);
			if (!e) throw mcp::ToolError("Cached missing-target problem no longer refers to an entity; run map_check again.");
			entity::remove(e, p.key);
			doc::update_object(d, o);
		}
		else if (p.type == Type::DuplicateFaceIDs)
		{
			auto *s = solid::cast(o);
			if (!s || p.face < 0 || p.face >= solid::face_count(s))
				throw mcp::ToolError("Cached duplicate-face problem is stale; run map_check again.");
			MapFace *f = solid::face(s, p.face);
			if (face_id(f) != p.face_id)
				throw mcp::ToolError("Cached face ID has changed; run map_check again.");
			int id;
			do { id = brush::next_face_id(d); } while (!used_face_ids.insert(id).second);
			f->SetFaceID(id);
			doc::update_object(d, o);
		}
		else if (repair(d, o, p, visible_only))
			doc::update_object(d, o);
		++result.fixed;
		if (std::find(result.ids.begin(), result.ids.end(), p.ids.front()) == result.ids.end())
			result.ids.push_back(p.ids.front());
	}
	if (result.fixed)
	{
		doc::set_modified(d);
		d->UpdateVisibilityAll();
		doc::update_all_views(d, MAPVIEW_UPDATE_OBJECTS);
	}
	return result;
}
} // namespace hm::check
