#pragma once
#include <string>
#include <vector>
#include "mcp/core.h"

namespace hm {
namespace visgroup {
std::vector<VisGroup *> all(MapDoc *d);
unsigned id(VisGroup *g);
std::string name(VisGroup *g);
bool automatic(VisGroup *g);
int visible(VisGroup *g); // -1 undefined, 0 hidden, 1 visible, 2 partial
VisGroup *parent(VisGroup *g);
std::vector<VisGroup *> children(VisGroup *g);
VisGroup *find(MapDoc *d, unsigned id);
VisGroup *find(MapDoc *d, const std::string &name);
bool contains(MapClass *o, VisGroup *g);
VisGroup *create(MapDoc *d, const std::string &name, VisGroup *parent = nullptr);
void add_objects(MapDoc *d, VisGroup *g, const std::vector<MapClass *> &objects, bool hide, bool remove_from_others);
void remove_objects(MapDoc *d, VisGroup *g, const std::vector<MapClass *> &objects);
void set_visible(MapDoc *d, VisGroup *g, bool show);
void remove(MapDoc *d, VisGroup *g);
void rename(MapDoc *d, VisGroup *g, const std::string &name);
std::vector<MapClass *> members(MapDoc *d, VisGroup *g);
}
namespace group {
MapClass *create(MapDoc *d, const std::vector<MapClass *> &objects);
std::vector<MapClass *> ungroup(MapDoc *d, const std::vector<MapClass *> &groups);
bool ignored(MapDoc *d);
void set_ignored(MapDoc *d, bool enabled);
}
namespace quickhide {
int count(MapDoc *d);
void hide(MapDoc *d, bool unselected);
void unhide(MapDoc *d);
}
namespace cordon {
struct State { Vec3 mins, maxs; bool enabled; };
State get(MapDoc *d);
void set(MapDoc *d, State state);
}
namespace gamecfg {
struct Config { std::string name, bsp, vis, rad, game_dir, bsp_dir; int map_format; };
Config get(MapDoc *d);
}
namespace pointfile {
std::vector<Vec3> load(MapDoc *d, const std::string &path = "");
void unload(MapDoc *d);
}
namespace portalfile {
std::vector<std::vector<Vec3>> load(MapDoc *d);
void unload(MapDoc *d);
}
}
