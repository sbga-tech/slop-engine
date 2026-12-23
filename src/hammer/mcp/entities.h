#pragma once
// Entity internals: FGD game data (GameData / GDclass / GDinputvariable), CEditGameClass access
// that also covers the world (worldspawn), entity connections (I/O), creation and tie/untie.
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "mcp/core.h"

namespace hm
{
using GameClassDef = ::GDclass;
using GameClassVar = ::GDinputvariable;
using GameClassIO = ::CClassInputOutputBase;
using EditGameClass = ::CEditGameClass;
using EntityConnection = ::CEntityConnection;

// ---------------------------------------------------------------------------
// FGD game data
// ---------------------------------------------------------------------------
namespace fgd
{
enum class ClassType
{
	Point,
	Solid,
	Base
};
const char *type_name(ClassType t); // "point", "solid", "base"

bool loaded();                                   // pGD != nullptr (a game configuration with an FGD is active)
int class_count();
GameClassDef *class_at(int index);
GameClassDef *find(const std::string &classname); // nullptr when unknown
GameClassDef *require(const std::string &classname); // or ToolError listing how to query classes

std::string name(GameClassDef *c);
std::string description(GameClassDef *c); // FGD description or the class name
ClassType type(GameClassDef *c);
bool is_npc(GameClassDef *c);
bool is_filter(GameClassDef *c);
std::vector<std::string> bases(GameClassDef *c);
bool bound_box(GameClassDef *c, Vec3 &mins, Vec3 &maxs); // explicit/inherited size(...); false leaves outputs unchanged
// Placement bounds: explicit/inherited size(...), else zero feet offset for PlayerClass
// descendants / info_player_* regardless of angles; false preserves model fallback bounds.
bool placement_bounds(GameClassDef *c, Vec3 &mins, Vec3 &maxs);
uint8_t *color(GameClassDef *c); // rgba

struct ChoiceItem
{
	std::string value;   // choices: string value; flags: decimal bit value
	std::string caption;
	bool default_on;     // flags only
	unsigned long bit;   // flags only
};
int var_count(GameClassDef *c);
GameClassVar *var_at(GameClassDef *c, int index);
GameClassVar *var_find(GameClassDef *c, const std::string &key);
std::string var_name(GameClassVar *v);
std::string var_long_name(GameClassVar *v);
std::string var_description(GameClassVar *v);
std::string var_type(GameClassVar *v); // "string", "integer", "choices", "flags", "studio", ...
bool var_is_flags(GameClassVar *v);
bool var_is_choices(GameClassVar *v);
std::string var_default(GameClassVar *v);
bool var_read_only(GameClassVar *v);
bool var_reportable(GameClassVar *v);
std::vector<ChoiceItem> var_items(GameClassVar *v); // choices / flags entries

int input_count(GameClassDef *c);
GameClassIO *input_at(GameClassDef *c, int index);
GameClassIO *input_find(GameClassDef *c, const std::string &name);
int output_count(GameClassDef *c);
GameClassIO *output_at(GameClassDef *c, int index);
GameClassIO *output_find(GameClassDef *c, const std::string &name);
std::string io_name(GameClassIO *io);
std::string io_type(GameClassIO *io); // "void", "integer", "bool", "string", "float", ...
std::string io_description(GameClassIO *io);

struct Helper
{
	std::string name;
	std::vector<std::string> params;
};
std::vector<Helper> helpers(GameClassDef *c);

// Spawnflag bits of the class: parses names (flag captions, case-insensitive) or integers.
unsigned long spawnflags_from_names(GameClassDef *c, const std::vector<std::string> &names);
} // namespace fgd

// ---------------------------------------------------------------------------
// CEditGameClass access: entities and the world (worldspawn keyvalues) share this.
// ---------------------------------------------------------------------------
namespace gameclass
{
EditGameClass *of(MapClass *o);        // nullptr unless o is a CMapEntity or CMapWorld
EditGameClass *require(MapDoc *d, int id); // entity or world by id, or ToolError
MapClass *owner(EditGameClass *gc);   // the CMapEntity / CMapWorld
GameClassDef *def(EditGameClass *gc);  // FGD class, nullptr for unknown classes
std::string classname(EditGameClass *gc);
// SetClass(classname, bLoading=false): rebuilds helpers; follow with doc::update_object.
void set_classname(EditGameClass *gc, const std::string &classname);
std::vector<std::pair<std::string, std::string>> keyvalues(EditGameClass *gc); // stored order
std::optional<std::string> get(EditGameClass *gc, const std::string &key);
void set(EditGameClass *gc, const std::string &key, const std::string &value); // virtual SetKeyValue
void remove(EditGameClass *gc, const std::string &key);                        // virtual DeleteKeyValue
unsigned long spawnflags(EditGameClass *gc);
void set_spawnflags(EditGameClass *gc, unsigned long flags);
int id(EditGameClass *gc);

// Connections (outputs) owned by this entity, in list order.
struct Connection
{
	EntityConnection *conn;
	std::string output;
	std::string target;
	std::string input;
	std::string param;
	float delay;
	int times_to_fire; // -1 = always
};
std::vector<Connection> connections(EditGameClass *gc);
// Creates + appends a CEntityConnection (source name = targetname). Caller handles undo/keep.
EntityConnection *add_connection(EditGameClass *gc, const std::string &output, const std::string &target,
                                 const std::string &input, const std::string &param, float delay, int timesToFire);
// Unlinks from the entity and from the targets' upstream lists, then frees it.
void remove_connection(EditGameClass *gc, EntityConnection *conn);
} // namespace gameclass

namespace entity
{
// CMapDoc::CreateEntity: a point entity at origin with its own "New Entity" undo step (not selected).
MapEntity *create_point(MapDoc *d, const std::string &classname, Vec3 origin);
// Entities whose targetname or classname equals name (case-insensitive), like Hammer's FindEntitiesByName.
std::vector<MapEntity *> find_by_name(MapDoc *d, const std::string &name);
} // namespace entity
} // namespace hm
