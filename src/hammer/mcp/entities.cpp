#include "mcp/prelude.h"

#include <cstdlib>
#include <cstring>

#include "gameconfig.h"

#include "mcp/entities.h"
#include "mcp/tools.h"

namespace hm
{
namespace
{
std::string cstr(const char *s) { return s ? std::string(s) : std::string(); }

bool ieq(const std::string &a, const char *b) { return b && _stricmp(a.c_str(), b) == 0; }
} // namespace

// ---------------------------------------------------------------------------
namespace fgd
{
const char *type_name(ClassType t)
{
	switch (t)
	{
	case ClassType::Point:
		return "point";
	case ClassType::Solid:
		return "solid";
	default:
		return "base";
	}
}

bool loaded() { return pGD != nullptr; }

int class_count() { return pGD ? pGD->GetClassCount() : 0; }

GameClassDef *class_at(int index) { return pGD->GetClass(index); }

GameClassDef *find(const std::string &classname)
{
	return pGD ? pGD->ClassForName(classname.c_str()) : nullptr;
}

GameClassDef *require(const std::string &classname)
{
	if (!loaded())
		throw mcp::ToolError("No FGD game data is loaded (check the game configuration)");
	GameClassDef *c = find(classname);
	if (!c)
		throw mcp::ToolError("unknown entity class '" + classname + "' (use entity_classes to search the FGD)");
	return c;
}

std::string name(GameClassDef *c) { return c->GetName(); }

std::string description(GameClassDef *c) { return c->GetDescription(); }

ClassType type(GameClassDef *c)
{
	if (c->IsBaseClass())
		return ClassType::Base;
	if (c->IsSolidClass())
		return ClassType::Solid;
	return ClassType::Point;
}

bool is_npc(GameClassDef *c) { return c->IsNPCClass(); }
bool is_filter(GameClassDef *c) { return c->IsFilterClass(); }

std::vector<std::string> bases(GameClassDef *c)
{
	std::vector<std::string> out;
	const auto &classes = c->GetBases();
	out.reserve(classes.Count());
	for (int i = 0; i < classes.Count(); ++i)
		out.emplace_back(classes[i]->GetName());
	return out;
}

bool bound_box(GameClassDef *c, Vec3 &mins, Vec3 &maxs)
{
	Vector low, high;
	if (!c->GetBoundBox(low, high))
		return false;
	mins = vec3(low);
	maxs = vec3(high);
	return true;
}

static bool player_class(GameClassDef *c)
{
	const char *classname = c->GetName();
	if (_stricmp(classname, "PlayerClass") == 0 || _strnicmp(classname, "info_player_", 12) == 0)
		return true;
	const auto &classes = c->GetBases();
	for (int i = 0; i < classes.Count(); ++i)
		if (player_class(classes[i]))
			return true;
	return false;
}

bool placement_bounds(GameClassDef *c, Vec3 &mins, Vec3 &maxs)
{
	if (bound_box(c, mins, maxs))
		return true;
	if (!player_class(c))
		return false;
	// Player origins denote their feet; editor-model pitch/roll must not change that offset.
	mins = maxs = {0, 0, 0};
	return true;
}

uint8_t *color(GameClassDef *c) { return reinterpret_cast<uint8_t *>(&c->GetColorRef()); }

int var_count(GameClassDef *c) { return c->GetVariableCount(); }
GameClassVar *var_at(GameClassDef *c, int index) { return c->GetVariableAt(index); }
GameClassVar *var_find(GameClassDef *c, const std::string &key) { return c->VarForName(key.c_str()); }
std::string var_name(GameClassVar *v) { return v->GetName(); }
std::string var_long_name(GameClassVar *v) { return v->GetLongName(); }
std::string var_description(GameClassVar *v) { return cstr(v->GetDescription()); }
std::string var_type(GameClassVar *v) { return v->GetTypeText(); }
bool var_is_flags(GameClassVar *v) { return v->GetType() == ivFlags; }
bool var_is_choices(GameClassVar *v) { return v->GetType() == ivChoices; }

std::string var_default(GameClassVar *v)
{
	if (var_is_flags(v))
	{
		int value;
		v->GetDefault(&value);
		return std::to_string(value);
	}
	char value[MAX_STRING];
	v->GetDefault(value);
	return value;
}

bool var_read_only(GameClassVar *v) { return v->IsReadOnly(); }
bool var_reportable(GameClassVar *v) { return v->IsReportable(); }

std::vector<ChoiceItem> var_items(GameClassVar *v)
{
	std::vector<ChoiceItem> out;
	const bool flags = var_is_flags(v);
	if (!flags && !var_is_choices(v))
		return out;
	const int count = flags ? v->GetFlagCount() : v->GetChoiceCount();
	out.reserve(count);
	for (int i = 0; i < count; ++i)
	{
		const auto &item = v->GetItem(i);
		out.push_back({flags ? std::to_string(item.iValue) : std::string(item.szValue), item.szCaption,
		               flags && item.bDefault, flags ? item.iValue : 0});
	}
	return out;
}

int input_count(GameClassDef *c) { return c->GetInputCount(); }
GameClassIO *input_at(GameClassDef *c, int index) { return c->GetInput(index); }
GameClassIO *input_find(GameClassDef *c, const std::string &n) { return c->FindInput(n.c_str()); }
int output_count(GameClassDef *c) { return c->GetOutputCount(); }
GameClassIO *output_at(GameClassDef *c, int index) { return c->GetOutput(index); }
GameClassIO *output_find(GameClassDef *c, const std::string &n) { return c->FindOutput(n.c_str()); }
std::string io_name(GameClassIO *io) { return io->GetName(); }
std::string io_type(GameClassIO *io) { return io->GetTypeText(); }
std::string io_description(GameClassIO *io) { return cstr(io->GetDescription()); }

std::vector<Helper> helpers(GameClassDef *c)
{
	std::vector<Helper> out;
	const int count = c->GetHelperCount();
	out.reserve(count);
	for (int i = 0; i < count; ++i)
	{
		const auto *h = c->GetHelper(i);
		Helper hp;
		hp.name = h->GetName();
		const int params = h->GetParameterCount();
		hp.params.reserve(params);
		for (int p = 0; p < params; ++p)
			hp.params.emplace_back(h->GetParameter(p));
		out.push_back(std::move(hp));
	}
	return out;
}

unsigned long spawnflags_from_names(GameClassDef *c, const std::vector<std::string> &names)
{
	unsigned long flags = 0;
	GameClassVar *sf = c ? var_find(c, "spawnflags") : nullptr;
	std::vector<ChoiceItem> items = sf && var_is_flags(sf) ? var_items(sf) : std::vector<ChoiceItem>{};
	for (const std::string &n : names)
	{
		char *end = nullptr;
		unsigned long long v = strtoull(n.c_str(), &end, 0);
		if (end && *end == '\0' && !n.empty())
		{
			if (v > UINT32_MAX)
				throw mcp::ToolError("spawnflag bit values must fit an unsigned 32-bit bitmask");
			flags |= static_cast<unsigned long>(v);
			continue;
		}
		bool found = false;
		for (const ChoiceItem &it : items)
		{
			if (_stricmp(it.caption.c_str(), n.c_str()) == 0)
			{
				flags |= it.bit;
				found = true;
				break;
			}
		}
		if (!found)
		{
			std::string known;
			for (const ChoiceItem &it : items)
				known += (known.empty() ? "" : ", ") + it.caption + " (" + it.value + ")";
			throw mcp::ToolError("unknown spawnflag '" + n + "'" + (known.empty() ? " (class has no spawnflags)" : "; known: " + known));
		}
	}
	return flags;
}
} // namespace fgd

// ---------------------------------------------------------------------------
namespace gameclass
{
EditGameClass *of(MapClass *o) { return dynamic_cast<EditGameClass *>(o); }

EditGameClass *require(MapDoc *d, int id)
{
	MapClass *o = obj::require_by_id(d, id);
	EditGameClass *gc = of(o);
	if (!gc)
		throw mcp::ToolError("map object " + std::to_string(id) + " is a " + obj::class_name(o) + ", not an entity (or the world)");
	return gc;
}

MapClass *owner(EditGameClass *gc) { return dynamic_cast<MapClass *>(gc); }
GameClassDef *def(EditGameClass *gc) { return gc->GetClass(); }
std::string classname(EditGameClass *gc) { return gc->GetClassName(); }
void set_classname(EditGameClass *gc, const std::string &cn) { gc->SetClass(cn.c_str(), false); }
int id(EditGameClass *gc) { return obj::id(owner(gc)); }

std::vector<std::pair<std::string, std::string>> keyvalues(EditGameClass *gc)
{
	std::vector<std::pair<std::string, std::string>> out;
	for (int i = gc->GetFirstKeyValue(); i != gc->GetInvalidKeyValue(); i = gc->GetNextKeyValue(i))
		out.emplace_back(gc->GetKey(i), gc->GetKeyValue(i));
	return out;
}

std::optional<std::string> get(EditGameClass *gc, const std::string &key)
{
	if (const char *value = gc->GetKeyValue(key.c_str()))
		return std::string(value);
	return std::nullopt;
}

void set(EditGameClass *gc, const std::string &key, const std::string &value) { gc->SetKeyValue(key.c_str(), value.c_str()); }
void remove(EditGameClass *gc, const std::string &key) { gc->DeleteKeyValue(key.c_str()); }

unsigned long spawnflags(EditGameClass *gc) { return gc->GetSpawnFlags(); }
void set_spawnflags(EditGameClass *gc, unsigned long flags) { set(gc, "spawnflags", std::to_string(flags)); }

std::vector<Connection> connections(EditGameClass *gc)
{
	std::vector<Connection> out;
	const int n = gc->Connections_GetCount();
	out.reserve(n);
	for (int i = 0; i < n; ++i)
	{
		auto *c = gc->Connections_Get(i);
		out.push_back({c, c->GetOutputName(), c->GetTargetName(), c->GetInputName(), c->GetParam(), c->GetDelay(), c->GetTimesToFire()});
	}
	return out;
}

EntityConnection *add_connection(EditGameClass *gc, const std::string &output, const std::string &target, const std::string &input,
                                 const std::string &param, float delay, int timesToFire)
{
	auto *c = new EntityConnection;
	const char *name = gc->GetKeyValue("targetname");
	c->SetSourceName(name ? name : "");
	c->SetOutputName(output.c_str());
	c->SetInputName(input.c_str());
	c->SetParam(param.c_str());
	c->SetDelay(delay);
	c->SetTimesToFire(timesToFire);
	gc->Connections_Add(c);
	c->SetTargetName(target.c_str());
	return c;
}

void remove_connection(EditGameClass *gc, EntityConnection *conn)
{
	gc->Connections_Remove(conn);
	if (auto *targets = conn->GetTargetEntityList())
	{
		FOR_EACH_OBJ(*targets, i)
			if (MapEntity *e = targets->Element(i))
				e->Upstream_Remove(conn);
	}
	delete conn;
}
} // namespace gameclass

// ---------------------------------------------------------------------------
namespace entity
{
MapEntity *create_point(MapDoc *d, const std::string &classname, Vec3 origin)
{
	return d->CreateEntity(classname.c_str(), origin.x, origin.y, origin.z);
}

std::vector<MapEntity *> find_by_name(MapDoc *d, const std::string &name)
{
	std::vector<MapEntity *> out;
	obj::for_each_descendant(doc::world(d), [&](MapClass *o) {
		if (MapEntity *e = cast(o))
		{
			auto tn = get(e, "targetname");
			if ((tn && ieq(*tn, name.c_str())) || ieq(classname(e), name.c_str()))
				out.push_back(e);
		}
		return true;
	});
	return out;
}
} // namespace entity
} // namespace hm
