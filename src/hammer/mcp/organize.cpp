#include "mcp/prelude.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include "ToolManager.h"
#include "VisGroup.h"

#include "mcp/organize.h"
#include "mcp/automation.h"
#include "mcp/tools.h"

namespace hm {
namespace {
void yes_boxes() { if (auto *s = automation::Scope::current()) s->set_message_box_answer(IDYES); }
void update_vis(MapDoc *d) {
	d->VisGroups_UpdateAll();
	d->UpdateVisibilityAll();
	doc::set_modified(d);
}
void mutable_group(VisGroup *g) {
	if (!g || visgroup::automatic(g)) throw mcp::ToolError("Automatic visgroups are managed by Hammer; choose a user visgroup.");
}
void valid_name(const std::string &s) {
	if (s.empty() || s.size() >= 128 || s.find('\0') != std::string::npos)
		throw mcp::ToolError("Visgroup name must contain 1..127 bytes and no NUL.");
}
struct SelectionModeGuard {
	MapDoc *d; bool was_ignored;
	explicit SelectionModeGuard(MapDoc *doc) : d(doc), was_ignored(group::ignored(doc)) { if (was_ignored) group::set_ignored(d, false); }
	~SelectionModeGuard() { if (was_ignored) group::set_ignored(d, true); }
};
std::filesystem::path derived_file(MapDoc *d, const char *extension) {
	auto p = std::filesystem::path(doc::path(d));
	if (p.empty()) throw mcp::ToolError("Save the map first or provide an explicit pointfile path.");
	p.replace_extension(extension); return p;
}
}
namespace visgroup {
std::vector<VisGroup *> all(MapDoc *d) {
	std::vector<VisGroup *> groups;
	const int n = d->VisGroups_GetCount();
	groups.reserve(n);
	for (int i = 0; i < n; ++i) groups.push_back(d->VisGroups_GetVisGroup(i));
	return groups;
}
unsigned id(VisGroup *g) { return g->GetID(); }
std::string name(VisGroup *g) { return g->GetName(); }
bool automatic(VisGroup *g) { return g->IsAutoVisGroup(); }
int visible(VisGroup *g) { return g->GetVisible(); }
VisGroup *parent(VisGroup *g) { return g->GetParent(); }
std::vector<VisGroup *> children(VisGroup *g) {
	std::vector<VisGroup *> groups;
	const int n = g->GetChildCount();
	groups.reserve(n);
	for (int i = 0; i < n; ++i) groups.push_back(g->GetChild(i));
	return groups;
}
VisGroup *find(MapDoc *d, unsigned n) {
	for (int i = 0, count = d->VisGroups_GetCount(); i < count; ++i) {
		auto *g = d->VisGroups_GetVisGroup(i);
		if (g->GetID() == n) return g;
	}
	return nullptr;
}
VisGroup *find(MapDoc *d,const std::string &n) {
	VisGroup *result = nullptr;
	for (int i = 0, count = d->VisGroups_GetCount(); i < count; ++i) {
		auto *g = d->VisGroups_GetVisGroup(i);
		if (_stricmp(g->GetName(), n.c_str()) != 0) continue;
		if (result) throw mcp::ToolError("More than one visgroup has that name; use its numeric id.");
		result = g;
	}
	return result;
}
bool contains(MapClass *o,VisGroup *g) { return o->IsInVisGroup(g) != 0; }
std::vector<MapClass *> members(MapDoc *d,VisGroup *g) {
	std::vector<MapClass *> out;
	obj::for_each_descendant(doc::world(d),[&](MapClass *o){ if(contains(o,g)) out.push_back(o); return true; });
	return out;
}
VisGroup *create(MapDoc *d,const std::string &n,VisGroup *p) {
	valid_name(n); if(p) mutable_group(p);
	auto *g = d->VisGroups_AddGroup(n.c_str(), false);
	if(!g) throw mcp::ToolError("Hammer could not create a visgroup (maximum 2000 groups).");
	if (p) d->VisGroups_SetParent(g, p);
	update_vis(d); return g;
}
void add_objects(MapDoc *d,VisGroup *g,const std::vector<MapClass *> &objects,bool hide,bool remove_from_others) {
	mutable_group(g);
	for(auto *o:objects) if(!d->VisGroups_ObjectCanBelongToVisGroup(o))
		throw mcp::ToolError(std::format("Object {} cannot belong to a user visgroup; use its containing group/entity instead.",obj::id(o)));
	CMapObjectList v;
	for (auto *o : objects) v.AddToTail(o);
	d->VisGroups_AddObjectsToVisGroup(v, g, hide, remove_from_others);
	update_vis(d);
}
void remove_objects(MapDoc *d,VisGroup *g,const std::vector<MapClass *> &objects) {
	mutable_group(g);
	for (auto *o : objects) o->RemoveVisGroup(g);
	update_vis(d);
}
void set_visible(MapDoc *d,VisGroup *g,bool show) { if(!g) throw mcp::ToolError("Visgroup not found."); d->VisGroups_ShowVisGroup(g, show); }
void remove(MapDoc *d,VisGroup *g) {
	mutable_group(g);
	d->VisGroups_CheckMemberVisibility(g); d->VisGroups_RemoveGroup(g);
}
void rename(MapDoc *d,VisGroup *g,const std::string &n) {
	mutable_group(g); valid_name(n); g->SetName(n.c_str()); update_vis(d);
}
}
namespace group {
bool ignored(MapDoc *d) { return doc::selection(d)->GetMode() == selectSolids; }
void set_ignored(MapDoc *d, bool enabled) {
	if (ignored(d) != enabled) doc::selection(d)->SetMode(enabled ? selectSolids : selectGroups);
}
MapClass *create(MapDoc *d,const std::vector<MapClass *> &objects) {
	if(objects.empty()) throw mcp::ToolError("Provide at least one object id to group.");
	for(auto *o:objects) if(obj::kind(o)==ObjKind::World || obj::kind(o)==ObjKind::Helper) throw mcp::ToolError("Only editable map objects can be grouped.");
	SelectionModeGuard mode(d); sel::set(d,objects); yes_boxes(); d->GroupSelectedObjects();
	auto selected=sel::objects(d);
	for(auto *o:selected) if(obj::kind(o)==ObjKind::Group) return o;
	throw mcp::ToolError("Hammer did not create a group; select editable world objects and try again.");
}
std::vector<MapClass *> ungroup(MapDoc *d,const std::vector<MapClass *> &groups) {
	for(auto *g:groups) if(obj::kind(g)!=ObjKind::Group) throw mcp::ToolError(std::format("Object {} is not a group.",obj::id(g)));
	SelectionModeGuard mode(d); sel::set(d,groups); d->UngroupSelectedObjects(); return sel::objects(d);
}
}
namespace quickhide {
int count(MapDoc *d) { return d->m_QuickHideGroup.Count(); }
void hide(MapDoc *d,bool unselected) {
	if (unselected) {
		d->QuickHide_HideUnselectedObjects();
		return;
	}
	auto *manager = d->GetTools();
	if (!manager) throw mcp::ToolError("This map has no tool manager; activate the map document before Quick Hide.");
	if (!manager->GetActiveTool()) {
		manager->SetTool(TOOL_POINTER);
		if (!manager->GetActiveTool()) throw mcp::ToolError("Hammer could not activate its selection tool for Quick Hide.");
	}
	d->QuickHide_HideObjects();
}
void unhide(MapDoc *d) { d->QuickHide_Unhide(); }
}
namespace cordon {
State get(MapDoc *d) {
	BoundBox *box;
	if (d->Cordon_GetSelectedCordonForEditing(&box))
		return {vec3(box->bmins), vec3(box->bmaxs), d->Cordon_IsCordoning()};
	Vector mins, maxs;
	d->GetBestVisibleBox(mins, maxs);
	return {vec3(mins), vec3(maxs), d->Cordon_IsCordoning()};
}
void set(MapDoc *d,State s) {
	if(!std::isfinite(s.mins.x)||!std::isfinite(s.mins.y)||!std::isfinite(s.mins.z)||!std::isfinite(s.maxs.x)||!std::isfinite(s.maxs.y)||!std::isfinite(s.maxs.z)||s.mins.x>=s.maxs.x||s.mins.y>=s.maxs.y||s.mins.z>=s.maxs.z)
		throw mcp::ToolError("Cordon mins/maxs must be finite, with mins smaller than maxs on every axis.");
	d->Cordon_SetEditCordon(s.mins, s.maxs);
	d->Cordon_SetCordoning(s.enabled);
	doc::update_all_views(d, MAPVIEW_UPDATE_OBJECTS);
}
}
namespace gamecfg {
Config get(MapDoc *d) {
	auto *g = d->GetGame();
	if (!g) throw mcp::ToolError("No game configuration is active for this map.");
	return {g->szName, g->szBSP, g->szVIS, g->szLIGHT, g->m_szModDir, g->szBSPDir, g->GetMapFormat()};
}
}
namespace pointfile {
std::vector<Vec3> load(MapDoc *d,const std::string &requested) {
	auto p = requested.empty() ? derived_file(d, gamecfg::get(d).map_format == mfHalfLife2 ? ".lin" : ".pts") : std::filesystem::absolute(requested);
	if(!std::filesystem::is_regular_file(p)) throw mcp::ToolError("Pointfile not found: "+p.string()+". Compile a leaking map first or provide path.");
	d->m_strLastPointFile = p.string().c_str(); yes_boxes(); d->LoadPointFile();
	std::vector<Vec3> out;
	out.reserve(d->m_PFPoints.Count());
	for (int i = 0; i < d->m_PFPoints.Count(); ++i) out.push_back(vec3(d->m_PFPoints[i]));
	if(out.empty()) throw mcp::ToolError("Hammer loaded no leak points from "+p.string()+"; check the pointfile format.");
	return out;
}
void unload(MapDoc *d) { d->UnloadPointFile(); }
}
namespace portalfile {
std::vector<std::vector<Vec3>> load(MapDoc *d) {
	auto p=derived_file(d,".prt"); if(!std::filesystem::is_regular_file(p)) throw mcp::ToolError("Portal file not found: "+p.string()+". Compile a sealed map with vbsp first.");
	yes_boxes(); d->LoadPortalFile(); auto *pf = d->m_pPortalFile;
	if(!pf) throw mcp::ToolError("Hammer could not load the portal file.");
	const auto &verts = pf->verts;
	const auto &counts = pf->vertCount;
	std::vector<std::vector<Vec3>> out;
	out.reserve(counts.Count());
	int pos = 0;
	for (int i = 0; i < counts.Count(); ++i) {
		int n = counts[i];
		if (n < 0 || n > verts.Count() - pos) throw mcp::ToolError("Hammer returned an inconsistent portal vertex list.");
		auto &portal = out.emplace_back();
		portal.reserve(n);
		for (int j = 0; j < n; ++j) portal.push_back(vec3(verts[pos++]));
	}
	return out;
}
void unload(MapDoc *d) { d->UnloadPortalFile(); }
}
}
