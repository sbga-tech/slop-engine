#pragma once
// Hammer object model API shared by every tool module.
//
// Everything here runs on Hammer's UI thread (tool handlers already do). Never cache object pointers
// across tool calls (undo/redo can free them) - cache ids.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "hammer.h"
#include "globalfunctions.h"
#include "history.h"
#include "mainfrm.h"
#include "mapclass.h"
#include "mapdoc.h"
#include "mapentity.h"
#include "mapface.h"
#include "mapgroup.h"
#include "mapsolid.h"
#include "mapworld.h"
#include "selection.h"

#include "mcp/undef_macros.h"

namespace hm
{
// Always initialised, unlike Vector. Converts to Vector implicitly; use vec3() for the way back.
struct Vec3
{
	float x = 0, y = 0, z = 0;
	operator Vector() const { return Vector(x, y, z); }
};
inline Vec3 vec3(const Vector &v) { return {v.x, v.y, v.z}; }

using MapDoc = ::CMapDoc;
using MapClass = ::CMapClass;
using MapWorld = ::CMapWorld;
using MapSolid = ::CMapSolid;
using MapFace = ::CMapFace;
using MapEntity = ::CMapEntity;
using MapGroup = ::CMapGroup;
using VisGroup = ::CVisGroup;
using Selection = ::CSelection;

enum class ObjKind
{
	World,
	Solid,
	Entity,
	Group,
	Helper, // CMapHelper subclasses (sprites, studio models, light cones, ...) owned by entities
	Other
};
// Strings in this API are UTF-8; Hammer stores paths in the ANSI code page.
std::string to_utf8(const char *ansi);
std::string to_ansi(const std::string &utf8);

const char *kind_name(ObjKind k); // "world", "solid", "entity", "group", "helper", "other"

// ---------------------------------------------------------------------------
// Documents
// ---------------------------------------------------------------------------
namespace doc
{
MapDoc *active();  // CMapDoc::GetActiveMapDoc(); nullptr when no map is open
MapDoc *require(); // active() or throw mcp::ToolError("No map document is open ...")
std::vector<MapDoc *> all(); // every open CMapDoc (CMapDoc::GetDocumentCount/GetDocument)
MapDoc *create();
MapDoc *open(const std::string &path);
bool save(MapDoc *d, const std::string &path = "");
void close(MapDoc *d, bool discard_changes = false);

MapWorld *world(MapDoc *d);
Selection *selection(MapDoc *d);
std::string path(MapDoc *d);  // CDocument::m_strPathName, "" for unsaved maps
std::string title(MapDoc *d); // document filename, or "Untitled" for unsaved maps; never a view caption
bool modified(MapDoc *d);
void set_modified(MapDoc *d); // CMapDoc::SetModifiedFlag(TRUE)

int grid_spacing(MapDoc *d);
void set_grid_spacing(MapDoc *d, int spacing); // updates views / status bar like the grid menu commands
bool snap_enabled(MapDoc *d);
void set_snap_enabled(MapDoc *d, bool enabled);
Vec3 snap(MapDoc *d, Vec3 p);                  // CMapDoc::Snap with the current grid

void update_all_views(MapDoc *d, int flags);   // CMapDoc::UpdateAllViews(flags)
// Call after changing an object's geometry/keys: CMapDoc::UpdateObject + bounds/visibility refresh.
void update_object(MapDoc *d, MapClass *obj);
// CMapDoc::AddObjectToWorld(obj, parent) (parent nullptr = world). The object must not be in a world yet.
void add_object(MapDoc *d, MapClass *obj, MapClass *parent = nullptr);
// CMapDoc::RemoveObjectFromWorld(obj, notifyChildren=true); does not free.
void remove_object(MapDoc *d, MapClass *obj);
// Deletes objects with undo support, exactly like Edit > Delete on that list (CMapDoc::DeleteObjectList).
// Set create_undo=false only while a caller-owned Undo step is active (e.g. CSG replacement).
void delete_objects(MapDoc *d, const std::vector<MapClass *> &objs, bool create_undo = true);

// Routes a menu/toolbar command (resource.h ID_*) through MFC exactly like the user picking it:
// SendMessage(WM_COMMAND) to the main frame, which forwards to the active view and document.
// Returns false when the command is disabled (its CCmdUI update handler disables it) or unhandled.
bool send_command(int commandId);
} // namespace doc

// ---------------------------------------------------------------------------
// Generic map objects
// ---------------------------------------------------------------------------
namespace obj
{
int id(MapClass *o);
MapGroup *create_group();
ObjKind kind(MapClass *o);
std::string class_name(MapClass *o); // e.g. "CMapSolid", "CMapStudioModel"
MapClass *parent(MapClass *o);       // nullptr for the world
std::vector<MapClass *> children(MapClass *o);
// Depth-first pre-order walk of root's descendants (root excluded). fn returns false to stop the walk.
void for_each_descendant(MapClass *root, const std::function<bool(MapClass *)> &fn);
MapClass *find_by_id(MapDoc *d, int id);    // searches the whole world, hidden objects included
MapClass *require_by_id(MapDoc *d, int id); // or throw ToolError("no map object with id N")
void bounds(MapClass *o, Vec3 &mins, Vec3 &maxs);
Vec3 center(MapClass *o);
bool visible(MapClass *o); // CMapClass::IsVisible (visgroups, quick hide, cordon)
std::vector<VisGroup *> visgroups(MapClass *o);
void calc_bounds(MapClass *o, bool full = true);           // CMapClass::CalcBounds
void post_update(MapClass *o, Notify_Dependent_t notify);      // CMapClass::PostUpdate
// Applies a row-major 4x4 transform (Source VMatrix layout) through CMapClass::DoTransform
// (children, texture lock and dependents handled by Hammer).
void transform(MapClass *o, const float m[4][4]);
// One-line summary used by listing tools: {id, kind, class, name/classname, bounds, parent, visible}.
std::string describe(MapClass *o);
} // namespace obj

// ---------------------------------------------------------------------------
// Solids and faces (basic access; editing helpers live in the brush/texture modules)
// ---------------------------------------------------------------------------
namespace solid
{
MapSolid *cast(MapClass *o); // nullptr unless o is a CMapSolid
int face_count(MapSolid *s);
MapFace *face(MapSolid *s, int index);
} // namespace solid

namespace face
{
struct TexInfo
{
	std::string material;   // e.g. "DEV/DEV_MEASUREGENERIC01B"
	float uaxis[4];         // xyz + shift
	float vaxis[4];
	float scale[2];         // u, v world units per texel
	float rotation;         // degrees (informational, as shown in the face edit dialog)
	int lightmap_scale;
	int smoothing_groups;
};
int id(MapFace *f);                  // face id (VMF "side" id)
MapSolid *owner(MapFace *f);         // parent solid
int index_in_owner(MapFace *f);      // index of f in owner's face list
void plane(MapFace *f, Vec3 &normal, float &dist);
std::vector<Vec3> points(MapFace *f); // polygon winding in Hammer order
TexInfo tex(MapFace *f);
bool has_displacement(MapFace *f);
// Finds a face by its face id anywhere in the document.
MapFace *find_by_id(MapDoc *d, int faceId);
} // namespace face

// ---------------------------------------------------------------------------
// Entities (keyvalue access; FGD and I/O helpers live in the entity module)
// ---------------------------------------------------------------------------
namespace entity
{
MapEntity *cast(MapClass *o); // nullptr unless o is a CMapEntity
std::string classname(MapEntity *e);
std::vector<std::pair<std::string, std::string>> keyvalues(MapEntity *e); // in Hammer's order, includes classname/origin as stored
std::optional<std::string> get(MapEntity *e, const std::string &key);
// CMapEntity::SetKeyValue - Hammer updates helpers, origin, name caches. Call doc::update_object afterwards.
void set(MapEntity *e, const std::string &key, const std::string &value);
void remove(MapEntity *e, const std::string &key);
bool is_point(MapEntity *e); // point entity (no solid children)
Vec3 origin(MapEntity *e);
} // namespace entity

// ---------------------------------------------------------------------------
// Selection
// ---------------------------------------------------------------------------
namespace sel
{
enum class Mode
{
	Replace,
	Add,
	Remove,
	Toggle
};
std::vector<MapClass *> objects(MapDoc *d); // CSelection::GetList
void clear(MapDoc *d);
void set(MapDoc *d, const std::vector<MapClass *> &objs, Mode mode = Mode::Replace);
std::vector<MapFace *> faces(MapDoc *d);
void set_faces(MapDoc *d, const std::vector<MapFace *> &faces, Mode mode = Mode::Replace);
} // namespace sel

// ---------------------------------------------------------------------------
// Undo history
// ---------------------------------------------------------------------------
// One undoable step named `name` (shown in Edit > Undo <name>):
//
//   hm::Undo undo(doc, "Create Block");
//   undo.keep(existing);       // BEFORE modifying an existing object (CHistory::Keep)
//   ... modify ...
//   undo.keep_new(created);    // AFTER adding a new object to the world (CHistory::KeepNew)
//
// Constructing it calls CHistory::MarkUndoPosition(current selection, name).
// Deleting objects with undo: use doc::delete_objects.
class Undo
{
public:
	Undo(MapDoc *d, const char *name);
	~Undo();
	Undo(const Undo &) = delete;
	Undo &operator=(const Undo &) = delete;
	void keep(MapClass *o);
	void keep_new(MapClass *o);

private:
	MapDoc *m_doc;
};
void undo(MapDoc *d); // Edit > Undo
void redo(MapDoc *d); // Edit > Redo

// ---------------------------------------------------------------------------
// VMF text round-trip (Hammer's own serializer/loader)
// ---------------------------------------------------------------------------
namespace vmf
{
// Serializes the given objects (with their children) exactly as Hammer saves them in a .vmf
// ("solid", "entity", "group" chunks, including "editor" blocks).
std::string serialize(MapDoc *d, const std::vector<MapClass *> &objs);

struct InsertOptions
{
	Vec3 offset{};                  // translation applied to the inserted objects
	MapClass *parent = nullptr;     // parent entity/group (nullptr = world)
	bool select = true;             // replace the selection with the new objects
	bool keep_ids = false;          // keep ids from the text when they are unused; otherwise assign new ids
	const char *undo_name = "Insert VMF";
};
// Parses VMF chunks ("solid", "entity", "group", or a full "world"/"versioninfo"... file) with Hammer's
// loader and adds the resulting objects to the document as one undo step. Returns the new top-level objects.
// Throws ToolError with the loader's message on malformed input.
std::vector<MapClass *> insert(MapDoc *d, const std::string &vmfText, const InsertOptions &opt = {});
} // namespace vmf
} // namespace hm
