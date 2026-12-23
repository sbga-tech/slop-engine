#include "mcp/prelude.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <sstream>

#include "faceeditsheet.h"
#include "mainfrm.h"
#include "maphelper.h"
#include "resource.h"

#include "mcp/core.h"
#include "mcp/entities.h"
#include "mcp/host.h"
#include "mcp/tools.h"

namespace hm
{
namespace
{
std::string convert(const char *text, int length, UINT from, UINT to)
{
    if (!length) return {};
    std::wstring wide(MultiByteToWideChar(from, 0, text, length, nullptr, 0), L'\0');
    MultiByteToWideChar(from, 0, text, length, wide.data(), static_cast<int>(wide.size()));
    std::string out(WideCharToMultiByte(to, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(to, 0, wide.data(), static_cast<int>(wide.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    return out;
}
// CUtlReference passes on the list's constness, which says nothing about the objects.
MapClass *object_at(const CMapObjectList &list, int i) { return const_cast<MapClass *>(list.Element(i).GetObject()); }
std::vector<MapClass *> to_vector(const CMapObjectList &list)
{
    std::vector<MapClass *> out;
    out.reserve(list.Count());
    FOR_EACH_OBJ(list, i) out.push_back(object_at(list, i));
    return out;
}
bool walk_descendants(MapClass *root, const std::function<bool(MapClass *)> &fn)
{
    const CMapObjectList &children = *root->GetChildren();
    FOR_EACH_OBJ(children, i) {
        MapClass *child = object_at(children, i);
        if (!fn(child) || !walk_descendants(child, fn)) return false;
    }
    return true;
}
}
std::string to_utf8(const char *ansi) { return convert(ansi, static_cast<int>(strlen(ansi)), CP_ACP, CP_UTF8); }
std::string to_ansi(const std::string &utf8) { return convert(utf8.data(), static_cast<int>(utf8.size()), CP_UTF8, CP_ACP); }
const char *kind_name(ObjKind k)
{
    switch (k) {
    case ObjKind::World: return "world";
    case ObjKind::Solid: return "solid";
    case ObjKind::Entity: return "entity";
    case ObjKind::Group: return "group";
    case ObjKind::Helper: return "helper";
    default: return "other";
    }
}
namespace doc
{
MapDoc *active() { return CMapDoc::GetActiveMapDoc(); }
MapDoc *require()
{
    auto d = active();
    if (!d) throw mcp::ToolError("No map document is open; call map_new or map_open first");
    return d;
}
std::vector<MapDoc *> all()
{
    std::vector<MapDoc *> docs;
    for (int i = 0; i < CMapDoc::GetDocumentCount(); ++i) docs.push_back(CMapDoc::GetDocument(i));
    return docs;
}
MapDoc *create()
{
    const auto previous = all();
    APP()->OnFileNew();
    auto d = active();
    if (!d || std::find(previous.begin(), previous.end(), d) != previous.end())
        throw mcp::ToolError("Hammer could not create a map; check the active game configuration and captured messages");
    host::refresh_instance();
    return d;
}
MapDoc *open(const std::string &filename)
{
    std::error_code ec;
    auto file = std::filesystem::absolute(to_ansi(filename), ec);
    if (ec || !std::filesystem::is_regular_file(file)) throw mcp::ToolError("Map file does not exist: " + filename);
    host::MapPathGuard ownership(to_utf8(file.string().c_str()));
    auto d = dynamic_cast<MapDoc *>(APP()->OpenDocumentFile(file.string().c_str()));
    if (!d) throw mcp::ToolError("Hammer failed to open map: " + filename);
    host::refresh_instance();
    return d;
}
bool save(MapDoc *d, const std::string &filename)
{
    std::string target = filename.empty() ? path(d) : filename;
    if (target.empty()) throw mcp::ToolError("An unsaved map needs a path; call map_save with path ending in .vmf");
    std::filesystem::path file(to_ansi(target));
    if (_stricmp(file.extension().string().c_str(), ".vmf") != 0) throw mcp::ToolError("map_save requires a .vmf path");
    std::error_code ec;
    file = std::filesystem::absolute(file, ec);
    if (ec) throw mcp::ToolError("Cannot resolve map_save path: " + target);
    host::MapPathGuard ownership(to_utf8(file.string().c_str()));
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) throw mcp::ToolError("Cannot create map save directory " + file.parent_path().string() + ": " + ec.message());
    if (!d->DoSave(file.string().c_str())) throw mcp::ToolError("Hammer failed to save map to " + file.string());
    host::refresh_instance();
    return true;
}
void close(MapDoc *d, bool discard_changes)
{
    if (modified(d) && !discard_changes) throw mcp::ToolError("Map has unsaved changes; save it or pass discard_changes:true");
    if (discard_changes) d->SetModifiedFlag(FALSE);
    d->OnCloseDocument();
    const auto remaining = all();
    if (std::find(remaining.begin(), remaining.end(), d) != remaining.end())
        throw mcp::ToolError("Hammer kept the document open; close any instance references and retry");
    host::refresh_instance();
}
MapWorld *world(MapDoc *d) { return d->GetMapWorld(); }
Selection *selection(MapDoc *d) { return d->GetSelection(); }
std::string path(MapDoc *d) { return to_utf8(d->GetPathName()); }
std::string title(MapDoc *d)
{
    // CMapDoc::UpdateTitle replaces m_strTitle with a view caption, including " - Top"
    // for unsaved maps. The document path is the authoritative map identity, not that caption.
    auto filename = path(d);
    if (filename.empty()) return "Untitled";
    const auto separator = filename.find_last_of("/\\");
    if (separator != std::string::npos) filename.erase(0, separator + 1);
    return filename;
}
bool modified(MapDoc *d) { return d->IsModified() != FALSE; }
void set_modified(MapDoc *d) { d->SetModifiedFlag(); }
int grid_spacing(MapDoc *d) { return d->GetGridSpacing(); }
void set_grid_spacing(MapDoc *d, int spacing)
{
    if (spacing < 1 || spacing > 512 || (spacing & (spacing - 1))) throw mcp::ToolError("Grid spacing must be a power of two from 1 to 512");
    d->SetGridSpacing(spacing);
}
bool snap_enabled(MapDoc *d) { return d->m_bSnapToGrid; }
void set_snap_enabled(MapDoc *d, bool enabled)
{
    d->m_bSnapToGrid = enabled;
    d->UpdateStatusBarSnap();
}
Vec3 snap(MapDoc *d, Vec3 p)
{
    if (snap_enabled(d)) {
        const float g = static_cast<float>(grid_spacing(d));
        p.x = std::floor(p.x / g + .5f) * g;
        p.y = std::floor(p.y / g + .5f) * g;
        p.z = std::floor(p.z / g + .5f) * g;
    }
    return p;
}
void update_all_views(MapDoc *d, int flags) { d->UpdateAllViews(flags); }
void update_object(MapDoc *d, MapClass *o)
{
    obj::calc_bounds(o, true);
    obj::post_update(o, Notify_Changed);
    d->UpdateObject(o);
    set_modified(d);
}
void add_object(MapDoc *d, MapClass *o, MapClass *parent) { d->AddObjectToWorld(o, parent); }
void remove_object(MapDoc *d, MapClass *o) { d->RemoveObjectFromWorld(o, true); }
void delete_objects(MapDoc *d, const std::vector<MapClass *> &objects, bool create_undo)
{
    if (objects.empty()) return;
    CMapObjectList list;
    for (auto o : objects) {
        if (obj::kind(o) == ObjKind::World || obj::kind(o) == ObjKind::Helper) throw mcp::ToolError("Delete the owning map object, not the world or an entity helper");
        bool covered = false;
        for (auto p = obj::parent(o); p; p = obj::parent(p))
            if (std::find(objects.begin(), objects.end(), p) != objects.end()) { covered = true; break; }
        if (!covered && list.Find(o) == -1) list.AddToTail(o);
    }
    std::optional<Undo> step;
    if (create_undo) step.emplace(d, "Delete Objects");
    d->DeleteObjectList(list);
    update_all_views(d, MAPVIEW_UPDATE_OBJECTS);
}
bool send_command(int command_id)
{
    CMainFrame *frame = GetMainWnd();
    if (!frame) return false;
    const HWND window = frame->GetSafeHwnd();
    std::function<int(HMENU)> enabled = [&](HMENU menu) -> int {
        for (int i = 0, count = GetMenuItemCount(menu); i < count; ++i) {
            if (auto child = GetSubMenu(menu, i)) {
                SendMessageA(window, WM_INITMENUPOPUP, reinterpret_cast<WPARAM>(child), MAKELPARAM(i, FALSE));
                if (int state = enabled(child); state != -1) return state;
            } else if (GetMenuItemID(menu, i) == static_cast<UINT>(command_id)) {
                return (GetMenuState(menu, i, MF_BYPOSITION) & (MF_DISABLED | MF_GRAYED)) == 0;
            }
        }
        return -1; // Area wrappers can also invoke commands absent from the current menu.
    };
    if (enabled(GetMenu(window)) == 0) return false;
    return frame->OnCmdMsg(command_id, CN_COMMAND, nullptr, nullptr) != FALSE;
}
}
namespace obj
{
int id(MapClass *o) { return o->GetID(); }
MapGroup *create_group() { return new CMapGroup; }
ObjKind kind(MapClass *o)
{
    if (dynamic_cast<CMapWorld *>(o)) return ObjKind::World;
    if (dynamic_cast<CMapSolid *>(o)) return ObjKind::Solid;
    if (dynamic_cast<CMapEntity *>(o)) return ObjKind::Entity;
    if (dynamic_cast<CMapGroup *>(o)) return ObjKind::Group;
    if (dynamic_cast<CMapHelper *>(o)) return ObjKind::Helper;
    return ObjKind::Other;
}
std::string class_name(MapClass *o) { return o->GetType(); }
MapClass *parent(MapClass *o) { return o->GetParent(); }
std::vector<MapClass *> children(MapClass *o) { return to_vector(*o->GetChildren()); }
void for_each_descendant(MapClass *root, const std::function<bool(MapClass *)> &fn)
{
    walk_descendants(root, fn);
}
MapClass *find_by_id(MapDoc *d, int wanted)
{
    auto root = static_cast<MapClass *>(doc::world(d));
    if (id(root) == wanted) return root;
    MapClass *found = nullptr;
    for_each_descendant(root, [&](MapClass *o) { if (id(o) != wanted) return true; found = o; return false; });
    return found;
}
MapClass *require_by_id(MapDoc *d, int wanted)
{
    auto o = find_by_id(d, wanted);
    if (!o) throw mcp::ToolError("No map object with id " + std::to_string(wanted));
    return o;
}
void bounds(MapClass *o, Vec3 &mins, Vec3 &maxs) { Vector a, b; o->GetBoundingBox(a, b); mins = vec3(a); maxs = vec3(b); }
Vec3 center(MapClass *o) { Vec3 a, b; bounds(o, a, b); return {(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f}; }
bool visible(MapClass *o) { return o->IsVisible() && o->IsVisGroupShown(); }
std::vector<VisGroup *> visgroups(MapClass *o)
{
    std::vector<VisGroup *> groups;
    for (int i = 0; i < o->GetVisGroupCount(); ++i) groups.push_back(o->GetVisGroup(i));
    return groups;
}
void calc_bounds(MapClass *o, bool full) { o->CalcBounds(full); }
void post_update(MapClass *o, Notify_Dependent_t notify) { o->PostUpdate(notify); }
void transform(MapClass *o, const float matrix[4][4])
{
    VMatrix m;
    std::memcpy(m.m, matrix, sizeof(m.m));
    o->Transform(m);
}
std::string describe(MapClass *o)
{
    std::ostringstream out;
    out << kind_name(kind(o)) << " #" << id(o);
    if (auto e = entity::cast(o)) out << " " << entity::classname(e) << " " << entity::get(e, "targetname").value_or("");
    return out.str();
}
}
namespace solid
{
MapSolid *cast(MapClass *o) { return dynamic_cast<MapSolid *>(o); }
int face_count(MapSolid *s) { return s->GetFaceCount(); }
MapFace *face(MapSolid *s, int index)
{
    if (index < 0 || index >= face_count(s)) throw mcp::ToolError("Face index is out of range");
    return s->GetFace(index);
}
}
namespace face
{
int id(MapFace *f) { return f->GetFaceID(); }
MapSolid *owner(MapFace *f) { return static_cast<MapSolid *>(f->GetParent()); }
int index_in_owner(MapFace *f)
{
    auto s = owner(f);
    return s ? s->GetFaceIndex(f) : -1;
}
void plane(MapFace *f, Vec3 &normal, float &distance) { normal = vec3(f->plane.normal); distance = f->plane.dist; }
std::vector<Vec3> points(MapFace *f)
{
    std::vector<Vec3> out;
    out.reserve(f->nPoints);
    for (int i = 0; i < f->nPoints; ++i) out.push_back(vec3(f->Points[i]));
    return out;
}
TexInfo tex(MapFace *f)
{
    TexInfo t{};
    const TEXTURE &tex = f->texture;
    t.material = tex.texture;
    for (int i = 0; i < 4; ++i) { t.uaxis[i] = tex.UAxis[i]; t.vaxis[i] = tex.VAxis[i]; }
    t.scale[0] = tex.scale[0]; t.scale[1] = tex.scale[1];
    t.rotation = tex.rotate; t.lightmap_scale = tex.nLightmapScale;
    for (int group = 1; group <= SMOOTHING_GROUP_MAX_COUNT; ++group)
        if (f->InSmoothingGroup(group)) t.smoothing_groups |= int(1u << (group - 1));
    return t;
}
bool has_displacement(MapFace *f) { return f->HasDisp(); }
MapFace *find_by_id(MapDoc *d, int wanted)
{
    MapFace *found = nullptr;
    obj::for_each_descendant(static_cast<MapClass *>(doc::world(d)), [&](MapClass *o) {
        if (auto s=solid::cast(o)) for(int i=0;i<solid::face_count(s);++i) if(id(solid::face(s,i))==wanted) {found=solid::face(s,i);return false;}
        return true;
    });
    return found;
}
}
namespace entity
{
MapEntity *cast(MapClass *o) { return dynamic_cast<MapEntity *>(o); }
std::string classname(MapEntity *e) { return gameclass::classname(e); }
std::vector<std::pair<std::string,std::string>> keyvalues(MapEntity *e) { return gameclass::keyvalues(e); }
std::optional<std::string> get(MapEntity *e,const std::string &key) { return gameclass::get(e,key); }
void set(MapEntity *e,const std::string &key,const std::string &value) { gameclass::set(e,key,value); }
void remove(MapEntity *e,const std::string &key) { gameclass::remove(e,key); }
bool is_point(MapEntity *e) { return !e->HasSolidChildren(); }
Vec3 origin(MapEntity *e) { Vector origin; e->GetOrigin(origin); return vec3(origin); }
}
namespace sel
{
std::vector<MapClass *> objects(MapDoc *d) { return to_vector(*d->GetSelection()->GetList()); }
void clear(MapDoc *d) { d->GetSelection()->SelectObject(nullptr, scClear | scSaveChanges); }
void set(MapDoc *d,const std::vector<MapClass *> &objects,Mode mode)
{
    if (mode==Mode::Replace) clear(d);
    const int cmd = mode==Mode::Remove ? scUnselect : mode==Mode::Toggle ? scToggle : scSelect;
    for (auto o:objects) d->GetSelection()->SelectObject(o, cmd);
}
std::vector<MapFace *> faces(MapDoc *d)
{
    std::vector<MapFace *> result;
    CFaceEditSheet *sheet = GetMainWnd()->GetFaceEditSheet();
    if (!sheet) return result;
    for (int i = 0; i < sheet->GetFaceListCount(); ++i)
        if (CMapClass::GetWorldObject(sheet->GetFaceListDataSolid(i)) == d->GetMapWorld()) result.push_back(sheet->GetFaceListDataFace(i));
    return result;
}
void set_faces(MapDoc *d, const std::vector<MapFace *> &list, Mode mode)
{
    if (!GetMainWnd()->GetFaceEditSheet()) throw mcp::ToolError("Hammer's face edit sheet is unavailable");
    // Only select: the sheet's current click mode could apply materials and create unrelated undo edits.
    const int only_select = scNoLift | scNoApply;
    if (mode == Mode::Replace) d->SelectFace(nullptr, 0, scClear | only_select);
    const int cmd = (mode == Mode::Remove ? scUnselect : mode == Mode::Toggle ? scToggle : scSelect) | only_select;
    for (auto f : list) {
        auto s = face::owner(f); auto i = face::index_in_owner(f);
        if (!s || i < 0) throw mcp::ToolError("Face has no owning solid");
        d->SelectFace(s, i, cmd);
    }
}
}
Undo::Undo(MapDoc *d,const char *name):m_doc(d)
{
    GetHistory()->MarkUndoPosition(d->GetSelection()->GetList(), name);
}
Undo::~Undo() = default;
void Undo::keep(MapClass *o) { GetHistory()->Keep(o); }
void Undo::keep_new(MapClass *o) { GetHistory()->KeepNew(o); }
void undo(MapDoc *) { if (!doc::send_command(ID_EDIT_UNDO)) throw mcp::ToolError("Nothing to undo"); }
void redo(MapDoc *) { if (!doc::send_command(ID_EDIT_REDO)) throw mcp::ToolError("Nothing to redo"); }
namespace {struct DocCheck {DocCheck(){mcp::set_doc_check([]{return doc::active()!=nullptr;});}} doc_check;}
}
